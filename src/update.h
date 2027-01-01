/* Il programma si aggiorna dalle versioni pubblicate su GitHub.
   Vita: scarica il VPK, lo controlla e cambia i propri file; la versione nuova parte al prossimo avvio.
   PC: avvisa e apre la pagina. PSP e prove (senza DJ_UPDATES): non fa niente. */
#ifndef UPDATE_H
#define UPDATE_H
#include <stddef.h>
#ifndef DJ_VERSION
#define DJ_VERSION "0.0"
#endif
#define UPDATE_PROJECT "https://github.com/figarocool/vitadj"
typedef enum { UPDATE_OFF, UPDATE_CHECKING, UPDATE_CURRENT, UPDATE_DOWNLOADING, UPDATE_READY, UPDATE_AVAILABLE, UPDATE_ERROR } UpdateState;
#ifdef DJ_UPDATES
void update_start(void);
void update_stop(void);
/* 1 quando i dischi sono fermi: solo allora si cerca, si scarica e si installa. */
void update_idle(int idle);
/* In "version" (almeno 16 lettere) il numero della versione trovata. */
UpdateState update_state(char *version);
/* Riparte con la versione nuova (solo Vita): da chiamare per ultima. */
void update_restart(void);
/* I pezzi, separati per poterli provare. */
int update_newer(const char *found, const char *ours);
int update_parse(const char *json, char *version, char *url, size_t cap, size_t *length, char sha[65]);
void update_sha256(const unsigned char *d, size_t n, char out[65]);
int update_unpack(const unsigned char *zip, size_t n, const char *folder);
#else
static inline void update_start(void){}
static inline void update_stop(void){}
static inline void update_idle(int idle){(void)idle;}
static inline UpdateState update_state(char *version){version[0]=0;return UPDATE_OFF;}
static inline void update_restart(void){}
#endif
#endif
