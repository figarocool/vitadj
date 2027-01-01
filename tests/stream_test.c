#include "audio.h"
#include <assert.h>
#include <math.h>
#include <mpg123.h>
#include <stdio.h>
#include <stdlib.h>
#undef main

/* Il brano intero decodificato in una volta: la cache deve contenere gli stessi campioni, senza salti. */
static int16_t *vero;static size_t veri;
static void originale(const char *path){int e=0;mpg123_handle *m=mpg123_new(NULL,&e);assert(m);mpg123_param(m,MPG123_FORCE_RATE,DJ_RATE,0);mpg123_param(m,MPG123_ADD_FLAGS,MPG123_FORCE_STEREO,0);mpg123_format_none(m);mpg123_format(m,DJ_RATE,MPG123_STEREO,MPG123_ENC_SIGNED_16);assert(mpg123_open(m,path)==MPG123_OK);size_t cap=0,n=0,got=0;int r;do{if(cap-n<65536){cap+=1<<20;vero=realloc(vero,cap);assert(vero);}r=mpg123_read(m,(unsigned char*)vero+n,65536,&got);n+=got;}while(r==MPG123_OK||r==MPG123_NEW_FORMAT);veri=n/4;mpg123_close(m);mpg123_delete(m);}
static size_t sbagliati(Track *t){size_t male=0;SDL_LockMutex(t->stream_mutex);for(long long f=t->stream_start;f<t->stream_end&&f<(long long)veri;f+=97){size_t at=(size_t)(f%DJ_STREAM_FRAMES);if(abs(t->stream_pcm[at*2]-vero[f*2])>64)male++;}SDL_UnlockMutex(t->stream_mutex);return male;}
static int pronto(Track *t,long long f){for(int k=0;k<300;k++){SDL_LockMutex(t->stream_mutex);int ok=f>=t->stream_start&&f+2048<t->stream_end;SDL_UnlockMutex(t->stream_mutex);if(ok)return 1;SDL_Delay(5);}return 0;}
static int dentro(Track *t,long long f){SDL_LockMutex(t->stream_mutex);int ok=f>=t->stream_start&&f<t->stream_end;SDL_UnlockMutex(t->stream_mutex);return ok;}
static void continua(Audio *a){
 AudioDeck *d=&a->deck[0];Track *t=d->track;float out[1024*2];int male=0;originale(t->path);
 audio_seek(d,0);d->playing=1;audio_render(a,out,1);assert(pronto(t,0));
 /* quattordici secondi, a 8 volte la velocita' vera: il contenuto deve restare quello del file */
 size_t rotti=0;for(int k=0;k<600;k++){audio_render(a,out,1024);SDL_Delay(3);if(k%20==0)rotti+=sbagliati(t);}
 printf("cache: campioni diversi dall'originale %zu\n",rotti);male+=rotti>0;
 /* loop di due secondi: dopo il primo giro non deve mai mancare il suono */
 d->loop=1;d->loop_end=floor(d->position);d->loop_start=d->loop_end-DJ_RATE*2;int vuoti=0;for(int k=0;k<300;k++){vuoti+=!dentro(t,(long long)d->position);audio_render(a,out,1024);SDL_Delay(3);}d->loop=0;
 printf("loop: blocchi senza musica %d\n",vuoti);male+=vuoti>0;
 /* disco girato all'indietro di due secondi, alla velocita' vera: si ammette solo qualche vuoto per rileggere */
 vuoti=0;for(int k=0;k<86;k++){d->position-=1024;vuoti+=!dentro(t,(long long)d->position);double p=d->position;audio_render(a,out,64);d->position=p;SDL_Delay(23);}
 printf("indietro: blocchi senza musica %d su 86\n",vuoti);male+=vuoti>12;
 /* subito dopo una rilettura l'MP3 non e' identico per qualche fotogramma: si guarda da due decimi in poi */
 SDL_Delay(50);SDL_LockMutex(t->stream_mutex);size_t storti=0;for(long long f=t->stream_start+DJ_RATE/5;f<t->stream_end;f+=97)storti+=abs(t->stream_pcm[(size_t)(f%DJ_STREAM_FRAMES)*2]-vero[f*2])>64;SDL_UnlockMutex(t->stream_mutex);
 printf("dopo la rilettura: campioni diversi %zu\n",storti);male+=storti>0;
 free(vero);assert(!male);
}
int main(int argc,char **argv){
 assert(argc==2);assert(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_TIMER)==0);
 Audio *a=calloc(1,sizeof(*a));assert(a&&audio_init(a,NULL));SDL_PauseAudioDevice(a->device,1);
 char error[256]={0};Track *t=track_decode(argv[1],error,sizeof(error));if(!t)fprintf(stderr,"%s\n",error);
 assert(t&&t->frames>DJ_RATE*2&&t->pcm==NULL);track_free(audio_install(a,0,t));assert(a->deck[0].track);
 a->deck[0].playing=1;a->cross=0;
 float out[2048*2];int ready=0;
 for(int wait=0;wait<300&&!ready;wait++){Track *stream=a->deck[0].track;SDL_LockMutex(stream->stream_mutex);ready=stream->stream_end>=2048;SDL_UnlockMutex(stream->stream_mutex);if(!ready)SDL_Delay(10);}
 assert(ready);audio_render(a,out,2048);double energy=0;for(size_t i=0;i<2048*2;i++)energy+=out[i]*out[i];assert(energy>1e-4);
 audio_seek(&a->deck[0],DJ_RATE*5);audio_render(a,out,1);ready=0;for(int wait=0;wait<300&&!ready;wait++){Track *stream=a->deck[0].track;SDL_LockMutex(stream->stream_mutex);ready=stream->stream_start>=DJ_RATE*5&&stream->stream_end>stream->stream_start;SDL_UnlockMutex(stream->stream_mutex);if(!ready)SDL_Delay(10);}assert(ready);audio_render(a,out,2048);energy=0;for(size_t i=0;i<2048*2;i++)energy+=out[i]*out[i];assert(energy>1e-4);
 continua(a);
 audio_close(a);free(a);SDL_Quit();puts("PSP stream test passed: bounded PCM cache and decoded playback");return 0;
}
