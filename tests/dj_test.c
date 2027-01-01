/* Serata simulata: un DJ usa gli stessi comandi del programma su brani di cui si conoscono BPM e battute. */
#define main vitadj_program_main
#define track_decode_progress slow_decode
#include "../src/main.c"
#undef main
#undef track_decode_progress
#include <assert.h>
Track *track_decode_progress(const char *,char *,size_t,SDL_atomic_t *);
static SDL_atomic_t fake_ms;static SDL_sem *decoded;static int had_job[2],due[2];static int decode_ms;static double now_s;static float block[735*2];
Track *slow_decode(const char *p,char *e,size_t c,SDL_atomic_t *g){int from=SDL_AtomicGet(&fake_ms);Track *t=track_decode_progress(p,e,c,g);SDL_SemPost(decoded);while(SDL_AtomicGet(&fake_ms)<from+decode_ms)SDL_Delay(0);return t;}
static double true_bpm[2],true_start[2];
/* I nomi dei file sono "ordine_bpm_inizio.mp3", con l'inizio in millesimi. */
static void truth(int i){const char *n=audio.deck[i].track->name;int order,bpm,ms;assert(sscanf(n,"%d_%d_%d",&order,&bpm,&ms)==3);true_bpm[i]=bpm;true_start[i]=ms/1000.;}
/* L'orologio finto resta fermo mentre il PC decodifica davvero, poi conta i secondi della Vita. */
static void step(void){for(int i=0;i<2;i++){if(decks[i].job&&!had_job[i]){SDL_SemWait(decoded);due[i]=SDL_AtomicGet(&fake_ms)+decode_ms;}had_job[i]=decks[i].job!=NULL;}for(int i=0;i<2;i++)if(decks[i].job&&SDL_AtomicGet(&fake_ms)>=due[i])while(!SDL_AtomicGet(&decks[i].job->done))SDL_Delay(1);if(recording.on)while((audio.record_write+DJ_RECORD_RING-__atomic_load_n(&audio.record_read,__ATOMIC_ACQUIRE))%DJ_RECORD_RING>DJ_RECORD_RING/2)SDL_Delay(1);audio_render(&audio,block,735);for(int i=0;i<1470;i++)assert(isfinite(block[i])&&fabsf(block[i])<=1);now_s+=1/60.;SDL_AtomicSet(&fake_ms,(int)(now_s*1000));update(1/60.f);}
static void go(double s){for(double end=now_s+s;now_s<end;)step();}
/* Distanza vera fra le battute dei due deck, in millisecondi. */
static double beat_error(void){truth(0);truth(1);double a=(audio.deck[0].position/DJ_RATE-true_start[0])*true_bpm[0]/60,b=(audio.deck[1].position/DJ_RATE-true_start[1])*true_bpm[1]/60,d=b-a;d-=floor(d+.5);return fabs(d)*60000/true_bpm[0]/audio.deck[0].pitch;}
int main(int argc,char **argv){
 setvbuf(stdout,NULL,_IOLBF,0);assert(argc==2);assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO));decoded=SDL_CreateSemaphore(0);window=SDL_CreateWindow("dj",0,0,1024,769,0);renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);assert(audio_init(&audio,NULL));SDL_PauseAudioDevice(audio.device,1);scan(argv[1]);assert(track_count==6);
 for(int i=0;i<track_count;i++){char e[256];Track *t=track_decode(tracks[i],e,sizeof(e));assert(t);track_free(audio_install(&audio,0,t));truth(0);double beat=60/true_bpm[0],d=(t->beat/DJ_RATE-true_start[0])/beat;d-=floor(d+.5);printf("  %-18s BPM %.2f, battuta %+.1f ms\n",t->name,t->bpm,d*beat*1000);assert(fabs(t->bpm-true_bpm[0])<.05&&fabs(d*beat)<.012);}
 /* A mano: il secondo brano aspetta PLAY, SYNC lo porta a tempo e ci resta. */
 active=0;load(0,tracks[0]);go(4);assert(audio.deck[0].playing);go(3);active=1;load(1,tracks[1]);go(4);assert(!audio.deck[1].playing);toggle();go(.3);sync_deck();assert(beat_error()<12);go(20);printf("  dopo 20 s di SYNC: %.1f ms\n",beat_error());assert(beat_error()<15);
 /* CUE: da fermo fissa il punto, mentre suona ci torna. */
 toggle();double stopped=audio.deck[1].position;cue(0);assert(audio.deck[1].cue==stopped);toggle();go(1);cue(0);assert(audio.deck[1].position==stopped&&!audio.deck[1].playing);
 /* L'anteprima in cuffia si sente anche col volume a zero. */
 audio.cross=0;audio.deck[1].volume=0;toggle();cue_monitor(1);audio.cue_mix=0;go(.5);float heard=0;for(int i=0;i<735;i++)heard+=fabsf(block[i*2+1]);assert(heard>.5f);cue_monitor(1);audio.deck[1].volume=1;audio.deck[1].cue=0;
 /* Automix con un decoder lento come sulla Vita: dissolvenze intere, a tempo, mai lo stesso brano di seguito. */
 for(decode_ms=0;decode_ms<=15000;decode_ms+=15000){while(decks[0].job||decks[0].changing||decks[1].job||decks[1].changing)step();audio.deck[0].playing=audio.deck[1].playing=0;audio.cross=0;audio.deck[0].pitch=1;active=0;selection=0;step();load(0,tracks[0]);go(5+decode_ms/1000.);assert(audio.deck[0].playing);if(!decode_ms)record_toggle();automix_toggle();
  int changes=0,fading=0;double began=0,worst=0;char last[1024];snprintf(last,sizeof(last),"%s",tracks[0]);
  for(double end=now_s+400;changes<5&&now_s<end;){step();if(auto_fade_active&&!fading){fading=1;began=now_s;}if(fading&&auto_fade_active){truth(0);truth(1);double ratio=true_bpm[0]/true_bpm[1];if(ratio>.9&&ratio<1.12)worst=fmax(worst,beat_error());}
   if(fading&&!auto_fade_active){fading=0;changes++;assert(strcmp(last,audio.deck[active].track->path));snprintf(last,sizeof(last),"%s",audio.deck[active].track->path);assert(now_s-began>5.5);assert(fabsf(audio.deck[active].pitch-1)<=.121f);}}
  printf("  automix, caricamento %d s: %d cambi, battute entro %.1f ms\n",decode_ms/1000,changes,worst);assert(changes==5&&worst<15);automix_stop();
  if(!decode_ms){go(9);assert(recording.on&&recording.tracks==6&&audio.record_lost==0);record_toggle();assert(!recording.on);
   FILE *f=fopen(recording.list,"r");assert(f);char riga[300];int n=0,prima=-1;while(fgets(riga,sizeof(riga),f)){int h,m,s;char nome[200];if(sscanf(riga,"%d:%d:%d %199s",&h,&m,&s,nome)!=4)continue;printf("    %s",riga);int t=h*3600+m*60+s;assert(t>prima);prima=t;const char *atteso=strrchr(tracks[n%track_count],'/')+1;assert(!strncmp(nome,atteso,strlen(nome)));n++;}fclose(f);assert(n==6);}}
 /* AUTO coi dischi fermi: parte da solo dalla coda, saltando un file che non c'e' piu' */
 decode_ms=0;while(decks[0].job||decks[0].changing||decks[1].job||decks[1].changing)step();
 for(int i=0;i<2;i++){audio.deck[i].playing=0;audio.deck[i].position=audio.deck[i].track->frames-5;}active=1;char primo[1024];snprintf(primo,sizeof(primo),"%s",tracks[0]);snprintf(tracks[0],sizeof(tracks[0]),"/sparito.mp3");selection=-1;step();automix_toggle();go(8);
 assert(audio.deck[1].playing&&!strcmp(audio.deck[1].track->path,tracks[1])&&audio.cross==1);automix_stop();
 audio.deck[1].playing=0;step();Track *pronto=audio.deck[1].track;automix_toggle();go(1);assert(audio.deck[1].playing&&audio.deck[1].track==pronto);automix_stop();snprintf(tracks[0],sizeof(tracks[0]),"%s",primo);
 SDL_Quit();puts("DJ tests passed: beat grid, sync, cue, headphone cue, automix with slow loading");fflush(stdout);_Exit(0);
}
