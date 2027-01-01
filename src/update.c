/* Aggiornamento da GitHub: lo stesso di Televideo Mondo, con l'attesa della pausa fra un brano e l'altro. */
#include "update.h"
#include <SDL.h>
#include <ctype.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#ifdef __vita__
#include <mbedtls/ssl.h>
#include <mbedtls/x509.h>
#include <psp2/appmgr.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <time.h>
#else
#include <sys/stat.h>
#endif
#define ULTIMA "https://api.github.com/repos/figarocool/vitadj/releases/latest"
#define PACCHETTO "VitaDJ.vpk"
#define MASSIMO_VPK (40u * 1024 * 1024)
#define MASSIMO_FILE (64u * 1024 * 1024)
#define MAX_FILE 40

typedef struct { unsigned char *dati; size_t lungo, limite; } Blocco;
static SDL_Thread *filo;
static SDL_atomic_t stato, smetti, libero;
static char trovata[16];          /* scritta prima di cambiare lo stato, poi solo letta */

/* --- la rete --- */

#ifdef __vita__
#define MEMORIA_RETE (1024 * 1024)
static char memoria_rete[MEMORIA_RETE];

static void accendi_rete(void)
{
    SceNetInitParam p = {memoria_rete, MEMORIA_RETE, 0};
    sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    sceNetInit(&p);              /* se e' gia' accesa torna un errore innocuo */
    sceNetCtlInit();
}

/* Tante Vita hanno l'orologio fermo ad anni fa e ogni certificato sembrerebbe
   "del futuro". In quel caso si salta solo la data: la firma si controlla sempre. */
static int senza_data(void *niente, mbedtls_x509_crt *cert, int livello, uint32_t *errori)
{
    (void)niente; (void)cert; (void)livello;
    *errori &= ~(uint32_t)(MBEDTLS_X509_BADCERT_FUTURE | MBEDTLS_X509_BADCERT_EXPIRED);
    return 0;
}

static CURLcode orologio_sbagliato(CURL *c, void *ssl, void *niente)
{
    (void)c; (void)niente;
    if (time(NULL) < 1798000000) mbedtls_ssl_conf_verify(ssl, senza_data, NULL);
    return CURLE_OK;
}
#endif

static size_t arriva(char *dati, size_t uno, size_t quanti, void *dove)
{
    Blocco *b = dove;
    size_t n = uno * quanti;
    size_t limite = b->limite;
    if (n > limite || b->lungo + n > limite) return 0;
    unsigned char *nuovo = realloc(b->dati, b->lungo + n + 1);
    if (!nuovo) return 0;
    b->dati = nuovo;
    memcpy(b->dati + b->lungo, dati, n);
    b->lungo += n;
    b->dati[b->lungo] = 0;           /* cosi' si puo' leggere anche come testo */
    return n;
}

/* Le cose uguali per tutti gli scaricamenti. */
static void prepara(CURL *c, const char *indirizzo, Blocco *b)
{
    curl_easy_setopt(c, CURLOPT_URL, indirizzo);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "vitadj/" DJ_VERSION);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 4L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, arriva);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, b);
#ifdef __vita__
    /* non app0: perche' durante un aggiornamento viene sganciata */
    curl_easy_setopt(c, CURLOPT_CAINFO, "ux0:app/VITADJ001/certificati.pem");
    curl_easy_setopt(c, CURLOPT_SSL_CTX_FUNCTION, orologio_sbagliato);
#endif
}

static int fermati(void *smetti, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d)
{
    (void)a; (void)b; (void)c; (void)d;
    return SDL_AtomicGet((SDL_atomic_t *)smetti);
}

static int rete_file(const char *indirizzo, Blocco *b, size_t limite, SDL_atomic_t *smetti)
{
    long codice = 0;
    *b = (Blocco){.limite = limite};
    CURL *suo = curl_easy_init();
    if (!suo) return 0;
    prepara(suo, indirizzo, b);
    /* un file grande puo' metterci quanto vuole, purche' non si fermi */
    curl_easy_setopt(suo, CURLOPT_LOW_SPEED_LIMIT, 200L);
    curl_easy_setopt(suo, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(suo, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(suo, CURLOPT_XFERINFOFUNCTION, fermati);
    curl_easy_setopt(suo, CURLOPT_XFERINFODATA, smetti);
    CURLcode errore = curl_easy_perform(suo);
    curl_easy_getinfo(suo, CURLINFO_RESPONSE_CODE, &codice);
    curl_easy_cleanup(suo);
    if (errore == CURLE_OK && b->dati) return (int)codice;
    free(b->dati);
    *b = (Blocco){0};
    return 0;
}

/* --- leggere la risposta e controllare il pacchetto --- */

/* "v1.35", "01.35" e "1.35" sono la stessa versione */
static void numeri(const char *s, int v[3])
{
    v[0] = v[1] = v[2] = 0;
    while (*s && !isdigit((unsigned char)*s)) s++;
    sscanf(s, "%d.%d.%d", &v[0], &v[1], &v[2]);
}

int update_newer(const char *t, const char *n)
{
    int a[3], b[3];
    numeri(t, a); numeri(n, b);
    for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] > b[i];
    return 0;
}

/* Il valore di una voce del JSON di GitHub, testo o numero. */
static const char *voce(const char *j, const char *nome, char *esce, size_t m)
{
    char cerca[40];
    snprintf(cerca, sizeof cerca, "\"%s\"", nome);
    j = strstr(j, cerca);
    if (!j) return NULL;
    j += strlen(cerca);
    while (*j == ' ' || *j == ':') j++;
    int testo = *j == '"';
    if (testo) j++;
    size_t n = 0;
    while (*j && (testo ? *j != '"' : isdigit((unsigned char)*j)) && n + 1 < m) esce[n++] = *j++;
    esce[n] = 0;
    return n ? j : NULL;
}

int update_parse(const char *json, char *versione, char *indirizzo, size_t m, size_t *lungo, char impronta[65])
{
    static const char PRIMA[] = UPDATE_PROJECT "/releases/download/";
    char s[100];
    if (!voce(json, "tag_name", versione, 16)) return 0;
    /* fra i file della versione si cerca il pacchetto della Vita */
    const char *q = json;
    do { q = voce(q, "name", s, sizeof s); } while (q && strcmp(s, PACCHETTO));
    if (!q || !voce(q, "size", s, sizeof s)) return 0;
    *lungo = strtoul(s, NULL, 10);
    if (!voce(q, "digest", s, sizeof s) || strncmp(s, "sha256:", 7) || strlen(s) != 71) return 0;
    memcpy(impronta, s + 7, 65);
    return voce(q, "browser_download_url", indirizzo, m) && !strncmp(indirizzo, PRIMA, sizeof PRIMA - 1)
        && *lungo > 1000 && *lungo <= MASSIMO_VPK;
}

/* --- impronta SHA-256: dice se il file e' arrivato intero ed e' proprio quello --- */

static Uint32 gira(Uint32 x, int n) { return x >> n | x << (32 - n); }

static void blocco_impronta(Uint32 h[8], const unsigned char *p)
{
    static const Uint32 K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    Uint32 w[64], a[8];
    for (int i = 0; i < 16; i++) w[i] = (Uint32)p[i * 4] << 24 | (Uint32)p[i * 4 + 1] << 16 | (Uint32)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (gira(w[i - 15], 7) ^ gira(w[i - 15], 18) ^ w[i - 15] >> 3)
                                       + (gira(w[i - 2], 17) ^ gira(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(a, h, sizeof a);
    for (int i = 0; i < 64; i++) {
        Uint32 x = a[7] + (gira(a[4], 6) ^ gira(a[4], 11) ^ gira(a[4], 25)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) + K[i] + w[i];
        Uint32 y = (gira(a[0], 2) ^ gira(a[0], 13) ^ gira(a[0], 22)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
        memmove(a + 1, a, 7 * sizeof *a);
        a[4] += x;
        a[0] = x + y;
    }
    for (int i = 0; i < 8; i++) h[i] += a[i];
}

void update_sha256(const unsigned char *d, size_t n, char esce[65])
{
    Uint32 h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    unsigned char fine[128] = {0};
    size_t i = 0, resto = n % 64, quanti = resto < 56 ? 64 : 128;
    for (; i + 64 <= n; i += 64) blocco_impronta(h, d + i);
    if (resto) memcpy(fine, d + i, resto);
    fine[resto] = 0x80;
    for (int k = 0; k < 8; k++) fine[quanti - 1 - (size_t)k] = (unsigned char)((Uint64)n * 8 >> (8 * k));
    for (size_t k = 0; k < quanti; k += 64) blocco_impronta(h, fine + k);
    for (int k = 0; k < 8; k++) snprintf(esce + k * 8, 9, "%08x", (unsigned)h[k]);
}

/* --- il VPK e' uno zip --- */

static unsigned due(const unsigned char *p) { return p[0] | (unsigned)p[1] << 8; }
static size_t quattro(const unsigned char *p) { return due(p) | (size_t)due(p + 2) << 16; }

static unsigned char *apri_file(const unsigned char *z, size_t n, const unsigned char *c, size_t *lungo)
{
    size_t dentro = quattro(c + 20), fuori = quattro(c + 24), dove = quattro(c + 42);
    unsigned come = due(c + 10);
    if (fuori > MASSIMO_FILE || dove > n || n - dove < 30 || quattro(z + dove) != 0x04034b50) return NULL;
    dove += 30 + due(z + dove + 26) + due(z + dove + 28);
    if (dove > n || dentro > n - dove) return NULL;
    unsigned char *d = malloc(fuori + 1);
    if (!d) return NULL;
    int bene = 0;
    if (come == 0 && dentro == fuori) { memcpy(d, z + dove, fuori); bene = 1; }
    else if (come == 8) {
        z_stream s = {0};
        s.next_in = (Bytef *)(z + dove); s.avail_in = (uInt)dentro;
        s.next_out = d; s.avail_out = (uInt)fuori + 1;
        if (inflateInit2(&s, -MAX_WBITS) == Z_OK) {
            bene = inflate(&s, Z_FINISH) == Z_STREAM_END && s.total_out == fuori;
            inflateEnd(&s);
        }
    }
    if (!bene || crc32(0, d, (uInt)fuori) != quattro(c + 16)) { free(d); return NULL; }
    *lungo = fuori;
    return d;
}

static void fai_cartella(const char *s)
{
#ifdef __vita__
    sceIoMkdir(s, 0777);
#else
    mkdir(s, 0777);
#endif
}

/* Solo nomi normali: niente "..", niente percorsi che partono da altrove. */
static int nome_buono(const char *s)
{
    if (!*s || *s == '/' || strstr(s, "..")) return 0;
    for (; *s; s++) if (!isalnum((unsigned char)*s) && !strchr("._-/", *s)) return 0;
    return 1;
}

static int scrivi(const char *dove, const unsigned char *d, size_t n)
{
    FILE *f = fopen(dove, "wb");
    if (!f) return 0;
    int bene = fwrite(d, 1, n, f) == n;
    if (fclose(f)) bene = 0;
    if (!bene || !(f = fopen(dove, "rb"))) return 0;
    /* si rilegge: una scheda piena o rovinata si scopre qui, non al prossimo avvio */
    static unsigned char pezzo[16384];
    size_t fatti = 0, k;
    while ((k = fread(pezzo, 1, sizeof pezzo, f)) > 0) {
        if (fatti + k > n || memcmp(pezzo, d + fatti, k)) { bene = 0; break; }
        fatti += k;
    }
    fclose(f);
    return bene && fatti == n;
}

/* Prima scrive tutto accanto, coi nomi ".nuovo"; solo se e' andato tutto bene
   scambia i file, e il programma per ultimo. */
int update_unpack(const unsigned char *z, size_t n, const char *cartella)
{
    static char nomi[MAX_FILE][128];
    char via[300], nuovo[320];
    int quanti = 0, bene = 1, programma = -1;
    if (n < 22) return 0;
    size_t f = n - 22;
    while (f && n - f < 66000 && quattro(z + f) != 0x06054b50) f--;
    if (quattro(z + f) != 0x06054b50) return 0;
    size_t c = quattro(z + f + 16);
    int voci = (int)due(z + f + 10);
    if (voci > MAX_FILE) return 0;
    for (int i = 0; i < voci && bene; i++) {
        if (c > n || n - c < 46 || quattro(z + c) != 0x02014b50) { bene = 0; break; }
        size_t ln = due(z + c + 28), tutto = 46 + ln + due(z + c + 30) + due(z + c + 32), lungo;
        if (ln >= sizeof nomi[0] || tutto > n - c) { bene = 0; break; }
        char *nome = nomi[quanti];
        memcpy(nome, z + c + 46, ln);
        nome[ln] = 0;
        if (!nome_buono(nome)) { bene = 0; break; }
        if (strlen(cartella) + ln >= sizeof via) { bene = 0; break; }
        snprintf(via, sizeof via, "%s%.127s", cartella, nome);
        for (char *s = via + strlen(cartella); (s = strchr(s, '/')); s++) { *s = 0; fai_cartella(via); *s = '/'; }
        if (ln && nome[ln - 1] != '/') {
            unsigned char *d = apri_file(z, n, z + c, &lungo);
            snprintf(nuovo, sizeof nuovo, "%s.nuovo", via);
            if (!strcmp(nome, "eboot.bin")) programma = quanti;
            quanti++;
            bene = d && scrivi(nuovo, d, lungo);
            free(d);
        }
        c += tutto;
    }
    if (programma < 0) bene = 0;
    for (int giro = 0; giro < 2; giro++)
        for (int i = 0; i < quanti; i++) {
            if ((i == programma) != giro) continue;
            snprintf(via, sizeof via, "%s%s", cartella, nomi[i]);
            snprintf(nuovo, sizeof nuovo, "%s.nuovo", via);
            if (!bene) { remove(nuovo); continue; }
            remove(via);               /* sulla Vita non si rinomina sopra un file che c'e' */
            if (rename(nuovo, via)) bene = 0;
        }
    return bene;
}

/* --- il filo --- */

/* Aspetta tre secondi di fila senza musica e senza caricamenti. Torna 0 se si chiude il programma. */
static int aspetta_pausa(void)
{
    for (int fermo = 0; fermo < 30;) {
        if (SDL_AtomicGet(&smetti)) return 0;
        fermo = SDL_AtomicGet(&libero) ? fermo + 1 : 0;
        SDL_Delay(100);
    }
    return 1;
}

static int lavora(void *niente)
{
    (void)niente;
    char indirizzo[300], impronta[65], versione[16];
    size_t lungo;
    Blocco b;
#ifdef __vita__
    sceKernelChangeThreadPriority(0, 191);      /* l'ultimo della fila: prima viene il suono */
#endif
    if (!aspetta_pausa()) return 0;
    SDL_AtomicSet(&stato, UPDATE_CHECKING);
#ifdef __vita__
    accendi_rete();
#endif
    if (curl_global_init(CURL_GLOBAL_DEFAULT)) { SDL_AtomicSet(&stato, UPDATE_ERROR); return 0; }
    int codice = rete_file(ULTIMA, &b, 1u << 20, &smetti);
    int c_e = codice == 200 && update_parse((const char *)b.dati, versione, indirizzo, sizeof indirizzo, &lungo, impronta);
    free(b.dati);
    /* nessuna versione pubblicata: non e' un errore, abbiamo gia' l'ultima */
    if (codice == 404) { SDL_AtomicSet(&stato, UPDATE_CURRENT); return 0; }
    if (!c_e) { SDL_AtomicSet(&stato, UPDATE_ERROR); return 0; }
    snprintf(trovata, sizeof trovata, "%s", versione + (versione[0] == 'v'));
    if (!update_newer(versione, DJ_VERSION)) { SDL_AtomicSet(&stato, UPDATE_CURRENT); return 0; }
#ifdef __vita__
    char nostra[65];
    if (!aspetta_pausa()) return 0;
    SDL_AtomicSet(&stato, UPDATE_DOWNLOADING);
    int bene = rete_file(indirizzo, &b, MASSIMO_VPK, &smetti) == 200 && b.lungo == lungo;
    if (bene) { update_sha256(b.dati, b.lungo, nostra); bene = !strcmp(nostra, impronta); }
    if (bene && !aspetta_pausa()) bene = 0;
    /* finche' e' agganciata come app0: la nostra cartella si legge soltanto */
    if (bene) sceAppMgrUmount("app0:");
    bene = bene && update_unpack(b.dati, b.lungo, "ux0:app/VITADJ001/");
    free(b.dati);
    SDL_AtomicSet(&stato, bene ? UPDATE_READY : UPDATE_ERROR);
#else
    SDL_AtomicSet(&stato, UPDATE_AVAILABLE);
#endif
    return 0;
}

void update_start(void)
{
    if (filo) return;
    SDL_AtomicSet(&smetti, 0);
    filo = SDL_CreateThreadWithStackSize(lavora, "aggiorna", 512 * 1024, NULL);
}

void update_stop(void)
{
    SDL_AtomicSet(&smetti, 1);
    if (filo) SDL_WaitThread(filo, NULL);
    filo = NULL;
}

void update_idle(int idle) { SDL_AtomicSet(&libero, idle); }

UpdateState update_state(char *version)
{
    UpdateState s = (UpdateState)SDL_AtomicGet(&stato);
    snprintf(version, 16, "%s", s >= UPDATE_CURRENT && s != UPDATE_ERROR ? trovata : "");
    return s;
}

void update_restart(void)
{
#ifdef __vita__
    sceAppMgrLoadExec("app0:eboot.bin", NULL, NULL);
#endif
}
