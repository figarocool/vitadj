#ifndef LANG_H
#define LANG_H
#include <stddef.h>
/* Le lingue del programma. L'italiano e' la chiave: tr("testo italiano") da' la frase nella lingua scelta. */
enum {LANG_IT,LANG_EN,LANG_ES,LANG_FR,LANG_DE,LANG_PT,LANGS};
const char *tr(const char *italian);
/* choice: -1 automatica (quella del sistema), altrimenti il numero della lingua. */
void lang_set(int choice);
int lang_choice(void);
int lang_now(void);
int lang_from_system(void);
const char *lang_label(void);
const char *lang_code(int lang);
/* Per le prove. */
size_t lang_rows(void);
const char *lang_row(size_t row,int lang);
#endif
