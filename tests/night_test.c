/* La registrazione della serata: niente persi, si riascolta anche se si spegne a meta', la scheda che inciampa, i WAV divisi. */
#include "record.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static Audio a;static Recording r;static float out[735*2];
static void vai(int secondi){for(int i=0;i<secondi*60;i++){while((a.record_write+DJ_RECORD_RING-__atomic_load_n(&a.record_read,__ATOMIC_ACQUIRE))%DJ_RECORD_RING>DJ_RECORD_RING/2)SDL_Delay(1);audio_render(&a,out,735);}}
static int esegui(const char *c){int k=system(c);if(k)printf("non riuscito: %s\n",c);return !k;}
int main(int argc,char **argv){
 char e[256],c[900];assert(argc==2&&!SDL_Init(SDL_INIT_AUDIO)&&audio_init(&a,NULL));SDL_PauseAudioDevice(a.device,1);
 Track *t=track_decode(argv[1],e,sizeof(e));assert(t);track_free(audio_install(&a,0,t));a.cross=0;a.deck[0].loop=1;a.deck[0].loop_start=0;a.deck[0].loop_end=(double)t->frames;a.deck[0].playing=1;
 assert(recording_start(&r,&a,e,sizeof(e)));int secondi=r.mp3?600:60;
 vai(secondi/2);SDL_Delay(300);
 /* si spegne adesso: quello che e' gia' sulla scheda deve aprirsi, e mancare di poco */
 SDL_Delay(5200);vai(1);SDL_Delay(200);snprintf(c,sizeof(c),"cp '%s' spento.%s",r.path,r.mp3?"mp3":"wav");assert(esegui(c));
 close(fileno(r.file));/* la scheda inciampa: il file aperto non vale piu' */
 recording_note(&r,3723.9,"Città di vetro");vai(secondi/2);
 assert(recording_state(&r)==RECORD_OK);double s=recording_seconds(&a);assert(fabs(s-(secondi+1))<.01&&a.record_lost==0&&recording_minutes_left(&r)!=0);assert(recording_stop(&r,&a)&&!r.on);
 FILE *f=fopen("esito.txt","w");fprintf(f,"%d %d %s %s\n",r.mp3,secondi,r.path,r.list);fclose(f);
 /* due registrazioni nello stesso secondo non si coprono */
 char prima[256];assert(recording_start(&r,&a,e,sizeof(e)));snprintf(prima,sizeof(prima),"%s",r.path);assert(recording_stop(&r,&a)&&recording_start(&r,&a,e,sizeof(e))&&strcmp(prima,r.path)&&recording_stop(&r,&a));
 printf("registrazione %s: %d secondi, persi 0\n",r.mp3?"MP3":"WAV",secondi+1);fflush(stdout);_Exit(0);
}
