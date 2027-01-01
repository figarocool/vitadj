/* Registra la serata: il suono del pubblico in un file, e accanto la scaletta dei brani.
   Vita e PC: MP3, circa 86 MB all'ora. PSP (o PC senza libmp3lame): WAV.
   Codifica e scrittura stanno in un filo loro: suono e schermo non aspettano mai la scheda. */
#ifndef VITADJ_RECORD_H
#define VITADJ_RECORD_H
#include "audio.h"
#include <stdio.h>
enum {RECORD_OK,RECORD_ERROR,RECORD_FULL};
typedef struct {
 int on,mp3,part,tracks;
 char path[256],list[256],base[200];
 FILE *file;unsigned long long bytes;void *lame;Audio *audio;SDL_Thread *thread;
 SDL_atomic_t stop,failed,free_mb;/* free_mb: -1 se non si sa */
} Recording;
int recording_start(Recording *r,Audio *a,char *error,size_t cap);
/* RECORD_OK finche' va tutto bene; altrimenti va chiusa con recording_stop. */
int recording_state(Recording *r);
int recording_stop(Recording *r,Audio *a);
double recording_seconds(Audio *a);
/* Minuti che stanno ancora nella memoria, -1 se non si sa. */
int recording_minutes_left(Recording *r);
/* Una riga nella scaletta: 00:14:32  Titolo */
void recording_note(Recording *r,double seconds,const char *title);
#endif
