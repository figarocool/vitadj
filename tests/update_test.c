/* Prova dell'aggiornamento: impronta, versioni, risposta di GitHub, VPK buoni e rovinati.
   uso: update_test file.vpk cartella/ */
#include "update.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int male;
static void vedi(const char *cosa, int bene) { printf("%s  %s\n", bene ? "ok  " : "MALE", cosa); if (!bene) male = 1; }
static int nuovi(const char *d) { char s[400]; snprintf(s, sizeof s, "find '%s' -name '*.nuovo' | grep -q .", d); return system(s) == 0; }
int main(int c, char **v)
{
    char h[65], ver[16], ind[300], s[500];
    size_t n = 0, lungo;
    if (c < 3) return 1;
    FILE *f = fopen(v[1], "rb"); fseek(f, 0, SEEK_END); n = (size_t)ftell(f); rewind(f);
    unsigned char *z = malloc(n), *y = malloc(n); if (fread(z, 1, n, f) != n) return 1; fclose(f);
    update_sha256((const unsigned char *)"abc", 3, h); vedi("impronta di abc", !strncmp(h, "ba7816bf8f01cfea", 16));
    snprintf(s, sizeof s, "sha256sum '%s'", v[1]); f = popen(s, "r"); char w[65] = ""; if (fscanf(f, "%64s", w) != 1) return 1; pclose(f);
    update_sha256(z, n, h); vedi("impronta del VPK come sha256sum", !strcmp(h, w));
    vedi("1.36 piu' nuova di 01.35", update_newer("v1.36", "01.35")); vedi("1.35 uguale", !update_newer("v1.35", "01.35"));
    vedi("1.9 piu' vecchia di 1.35", !update_newer("v1.9", "01.35")); vedi("2.0 piu' nuova", update_newer("2.0", "01.35"));
#define J(nome, dig, url) "{\"tag_name\":\"v1.36\",\"name\":\"x\",\"assets\":[{\"name\":\"altro.zip\",\"size\":5,\"digest\":\"sha256:00\"},{\"name\": \"" nome "\",\"uploader\":{\"login\":\"a\"},\"size\": 5000,\"digest\":\"" dig "\",\"browser_download_url\":\"" url "\"}]}"
#define D "sha256:ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"
#define U UPDATE_PROJECT "/releases/download/v1.36/VitaDJ.vpk"
    vedi("risposta di GitHub", update_parse(J("VitaDJ.vpk", D, U), ver, ind, sizeof ind, &lungo, h) && lungo == 5000 && !strcmp(ver, "v1.36") && !strcmp(ind, U) && !strcmp(h, D + 7));
    vedi("senza impronta: rifiutata", !update_parse(J("VitaDJ.vpk", "", U), ver, ind, sizeof ind, &lungo, h));
    vedi("altro indirizzo: rifiutata", !update_parse(J("VitaDJ.vpk", D, "https://altro.example/a.vpk"), ver, ind, sizeof ind, &lungo, h));
    vedi("senza VPK: rifiutata", !update_parse(J("boh.vpk", D, U), ver, ind, sizeof ind, &lungo, h));
    vedi("risposta vuota: rifiutata", !update_parse("{}", ver, ind, sizeof ind, &lungo, h));
    vedi("VPK buono installato", update_unpack(z, n, v[2]) && !nuovi(v[2]));
    vedi("due volte di fila", update_unpack(z, n, v[2]) && !nuovi(v[2]));
    vedi("VPK tagliato: rifiutato", !update_unpack(z, n / 2, v[2]) && !nuovi(v[2]));
    int passati = 0;
    for (int i = 0; i < 60; i++) { memcpy(y, z, n); y[(n / 60) * (size_t)i + 77] ^= 0x55; passati += update_unpack(y, n, v[2]); }
    printf("      VPK con un byte rovinato accettati: %d su 60 (solo dove non conta)\n", passati);
    for (int i = 0; i < 400; i++) { memcpy(y, z, n); y[n - 1 - (size_t)i * 3 % 1200] ^= (unsigned char)(1 + i); update_unpack(y, n, v[2]); }
    memcpy(y, z, n); for (size_t i = n - 1500; i + 9 < n; i++) if (!memcmp(y + i, "eboot.bin", 9)) memcpy(y + i, "../oot.bi", 9);
    vedi("nome che esce dalla cartella: rifiutato", !update_unpack(y, n, v[2]));
    vedi("alla fine i file sono quelli buoni", update_unpack(z, n, v[2]) && !nuovi(v[2]));
    free(z); free(y);
    return male;
}
