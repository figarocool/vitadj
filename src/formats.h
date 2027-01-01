/* I formati oltre all'MP3: WAV, AIFF, FLAC, OGG Vorbis e OPUS. Sempre stereo in virgola mobile. */
#ifndef VITADJ_FORMATS_H
#define VITADJ_FORMATS_H
#include <stddef.h>
typedef struct Source Source;
/* 1 se il contenuto e' di uno di questi formati (si guarda il file, non il nome). */
int source_recognised(const char *path);
Source *source_open(const char *path,char *error,size_t cap);
int source_rate(const Source *s);
/* Lunghezza in campioni, 0 se il file non la dice. */
long long source_length(const Source *s);
/* Campioni letti, 0 alla fine, -1 se il file e' rovinato. */
long source_read(Source *s,float *stereo,size_t frames);
/* Copertina dentro il file, o NULL; resta della sorgente. */
const unsigned char *source_cover(const Source *s,size_t *size);
void source_close(Source *s);
#endif
