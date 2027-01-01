/* Funzioni nuove del motore: formati, brani lunghi, limitatore, tonalita', bassi, filtro, uscita con eco. */
#include "audio.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static Audio a;static float out[DJ_RATE*2];
static Track *tone(double hz,double level,int seconds){Track *t=calloc(1,sizeof(*t));t->frames=(size_t)DJ_RATE*(size_t)seconds;t->pcm=malloc(t->frames*4);for(size_t i=0;i<t->frames;i++)t->pcm[i*2]=t->pcm[i*2+1]=(int16_t)(32767*level*sin(6.283185307*hz*i/DJ_RATE));t->bpm=120;return t;}
static double rms(const float *v,size_t n){double s=0;for(size_t i=0;i<n;i++)s+=v[i*2]*v[i*2];return sqrt(s/n);}
static double hertz(const float *v,size_t n){int c=0;for(size_t i=1;i<n;i++)if(v[i*2-2]<0&&v[i*2]>=0)c++;return (double)c*DJ_RATE/n;}
static AudioDeck *start(double hz,double level){AudioDeck *d=&a.deck[0];track_free(audio_install(&a,0,tone(hz,level,20)));d->playing=1;d->pitch=1;d->kill=d->keylock=0;d->sweep=0;a.cross=0;a.limit=1;audio_render(&a,out,DJ_RATE/2);return d;}
int main(int argc,char **argv){
 setvbuf(stdout,NULL,_IOLBF,0);assert(!SDL_Init(SDL_INIT_AUDIO)&&audio_init(&a,NULL));SDL_PauseAudioDevice(a.device,1);char e[256];
 /* Ogni file contiene la stessa nota di 440 Hz lunga 3 secondi: durata, intonazione e volume devono restare quelli. */
 for(int i=1;i<argc;i++){e[0]=0;Track *t=track_decode(argv[i],e,sizeof(e));if(strstr(argv[i],"rotto")){assert(!t&&e[0]);continue;}if(!t){printf("%s: %s\n",argv[i],e);return 1;}
  assert(audio_supported(argv[i]));float *v=malloc(DJ_RATE*2*sizeof(float));for(int k=0;k<DJ_RATE;k++)v[k*2]=t->pcm[(k+DJ_RATE)*(t->mono?1:2)]/32768.f;double hz=hertz(v,DJ_RATE),r=rms(v,DJ_RATE),s=t->frames/(double)DJ_RATE;free(v);
  printf("  %-16s %.2f s  %.0f Hz  volume %.3f%s\n",strrchr(argv[i],'/')+1,s,hz,r,t->mono?"  (mono: brano lungo)":"");assert(fabs(hz-440)<1.5&&fabs(r-.3535)<(strstr(argv[i],".mp3")?.025:.006)&&fabs(s-(strstr(argv[i],"lungo")?30:3))<.08);assert(t->mono==(strstr(argv[i],"lungo")!=NULL));track_free(t);}
 /* Limitatore: due brani al massimo non vengono mai tagliati, e uno solo a volume normale resta identico. */
 AudioDeck *d=start(200,.99);track_free(audio_install(&a,1,tone(200,.99,20)));a.deck[1].playing=1;audio_seek(d,0);a.cross=.5f;a.master=1;audio_render(&a,out,DJ_RATE);int cut=0;for(int i=0;i<DJ_RATE*2;i++)cut+=fabsf(out[i])>.985f;assert(!cut&&rms(out,DJ_RATE)>.6);a.deck[1].playing=0;a.master=.8f;
 /* Tonalita' bloccata: la velocita' cambia, la nota no, e non ci sono scatti. */
 for(int k=0;k<2;k++){d=start(440,.5);d->pitch=k?.92f:1.08f;audio_render(&a,out,DJ_RATE);double loose=hertz(out,DJ_RATE);d->keylock=1;audio_render(&a,out,DJ_RATE/4);double from=d->position;audio_render(&a,out,DJ_RATE);double locked=hertz(out,DJ_RATE),jump=0;for(int i=1;i<DJ_RATE;i++)jump=fmax(jump,fabs(out[i*2]-out[i*2-2]));
  printf("  pitch %+.0f%%: nota libera %.0f Hz, bloccata %.0f Hz\n",(d->pitch-1)*100,loose,locked);assert(fabs(loose-440*d->pitch)<2&&fabs(locked-440)<4&&fabs(d->position-from-DJ_RATE*d->pitch)<2&&jump<.05&&rms(out,DJ_RATE)>.25);}
 /* Bassi via: spariscono i 50 Hz e restano i 2000. */
 for(int k=0;k<2;k++){d=start(k?2000:50,.5);audio_render(&a,out,DJ_RATE);double before=rms(out,DJ_RATE);d->kill=1;audio_render(&a,out,DJ_RATE/2);audio_render(&a,out,DJ_RATE);double db=20*log10(rms(out,DJ_RATE)/before);printf("  bassi via a %d Hz: %.1f dB\n",k?2000:50,db);assert(k?fabs(db)<1:db<-30);}
 /* Filtro: a sinistra taglia gli alti, a destra i bassi, al centro non tocca niente. */
 static const float way[3]={-1,1,0};for(int k=0;k<3;k++)for(int h=0;h<2;h++){d=start(h?5000:50,.5);audio_render(&a,out,DJ_RATE);double before=rms(out,DJ_RATE);d->sweep=way[k];audio_render(&a,out,DJ_RATE);audio_render(&a,out,DJ_RATE);double db=20*log10(rms(out,DJ_RATE)/before+1e-9);printf("  filtro %+.0f a %d Hz: %.1f dB\n",way[k],h?5000:50,db);assert(k==2?fabs(db)<.01:(k==0)==(h==1)?db<-30:k==1||fabs(db)<4);}
 /* Uscita con eco: il brano si ferma, la coda si sente, cala e finisce. */
 d=start(440,.5);audio_render(&a,out,DJ_RATE);audio_echo_out(d);double stop=d->position;assert(!d->playing&&d->echo_out>0);audio_render(&a,out,DJ_RATE/2);double tail=rms(out,DJ_RATE/2);audio_render(&a,out,DJ_RATE);audio_render(&a,out,DJ_RATE);double later=rms(out,DJ_RATE);for(int i=0;i<3;i++)audio_render(&a,out,DJ_RATE);printf("  eco: %.3f, poi %.3f, poi %.3f\n",tail,later,rms(out,DJ_RATE));assert(tail>.05&&later<tail/2&&rms(out,DJ_RATE)==0&&d->position==stop&&d->echo_out==0);
 audio_close(&a);SDL_Quit();puts("Features tests passed: formats, long tracks, limiter, key lock, bass kill, filter, echo out");return 0;
}
