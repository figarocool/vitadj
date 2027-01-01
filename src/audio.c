#include "audio.h"
/* Le prove su PC compilano la parte PSP, ma senza le chiamate alla console. */
#if defined(__PSP__) && !defined(__linux__)
#define PSP_CONSOLE
#include <pspthreadman.h>
#endif
#include "lang.h"
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#endif
#ifndef __PSP__
#include "formats.h"
#endif
#include <mpg123.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef TRACK_LIMIT /* le prove ne danno uno piccolo */
#elif defined(__PSP__)
#define TRACK_LIMIT (12u*1024u*1024u)
#elif defined(__vita__)
/* Tre brani insieme, due sui piatti e uno in arrivo, devono stare nella memoria chiesta in main.c. */
#define TRACK_LIMIT (88u*1024u*1024u)
#else
#define TRACK_LIMIT (512u*1024u*1024u)
#endif
#ifdef __PSP__
#define COVER_LIMIT (2u*1024u*1024u)
#else
#define COVER_LIMIT (16u*1024u*1024u)
#endif
#ifdef __PSP__
#define MP3_BUFFER (32*1024)
#define DJ_LIGHT 1
#else
#define MP3_BUFFER (128*1024)
#define DJ_LIGHT 0
#endif
/* mpg123 legge pochi byte per volta e sulle console ogni lettura costa: qui il file arriva a pezzi grandi. */
static ssize_t mp3_read(void *file,void *out,size_t n){size_t got=fread(out,1,n,file);return !got&&ferror((FILE*)file)?-1:(ssize_t)got;}
static off_t mp3_seek(void *file,off_t to,int from){return fseek(file,(long)to,from)?-1:(off_t)ftell(file);}
static void mp3_close(void *file){fclose(file);}
static int mp3_open(mpg123_handle *m,const char *path){
 if(mpg123_replace_reader_handle(m,mp3_read,mp3_seek,mp3_close)!=MPG123_OK)return 0;
 FILE *file=fopen(path,"rb");if(!file)return 0;
 setvbuf(file,NULL,_IOFBF,MP3_BUFFER);return mpg123_open_handle(m,file)==MPG123_OK;
}
static float clamp(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
#ifdef __PSP__
static void stream_configure(mpg123_handle *m){mpg123_param(m,MPG123_FORCE_RATE,DJ_RATE,0);mpg123_param(m,MPG123_ADD_FLAGS,MPG123_FORCE_STEREO,0);mpg123_format_none(m);mpg123_format(m,DJ_RATE,MPG123_STEREO,MPG123_ENC_SIGNED_16);}
/* Tiene piena la riserva di musica di un deck. Dietro al punto che suona ne restano alcuni secondi:
   cosi' loop e scratch all'indietro non devono rileggere il file. */
static int stream_worker(void *data){
 Track *t=data;int err=0;mpg123_handle *m=mpg123_new(NULL,&err);if(!m)return 0;
 stream_configure(m);if(!mp3_open(m,t->path)){mpg123_delete(m);return 0;}
#ifdef PSP_CONSOLE
 /* Prima la musica, poi lo schermo (32), per ultimo il caricamento: sulla PSP il numero piu' basso passa davanti. */
 sceKernelChangeThreadPriority(sceKernelGetThreadId(),28);
#endif
 static const size_t CHUNK=4096;int16_t decoded[4096*2];int rewinding=0;/* sta rileggendo da prima del punto che suona */
 while(!SDL_AtomicGet(&t->stream_stop)){
  SDL_LockMutex(t->stream_mutex);long long wanted=t->stream_request,begin=-1;if(wanted<=t->stream_end)rewinding=0;
  if(wanted<t->stream_start){rewinding=t->stream_start-wanted<DJ_RATE/2;begin=rewinding?SDL_max(0,wanted-DJ_RATE):wanted;}/* poco indietro: e' uno scratch, si riparte da un secondo prima */
  else if(wanted>t->stream_end+(rewinding?DJ_RATE*2:DJ_RATE/2)){begin=wanted;rewinding=0;}
  if(begin>=0){t->stream_start=t->stream_end=begin;SDL_UnlockMutex(t->stream_mutex);if(mpg123_seek(m,begin,SEEK_SET)<0)SDL_Delay(4);continue;}
  if(wanted-DJ_STREAM_BEHIND>t->stream_start)t->stream_start=SDL_min(wanted-DJ_STREAM_BEHIND,t->stream_end);
  long long write_at=t->stream_end,ahead=write_at-wanted;int full=write_at-t->stream_start+(long long)CHUNK>DJ_STREAM_FRAMES;SDL_UnlockMutex(t->stream_mutex);
  /* Si decodifica solo quando c'e' posto per un blocco intero: buttarne via una parte farebbe saltare il brano. */
  if(full){SDL_Delay(4);continue;}
  size_t bytes=0;int result=mpg123_read(m,(unsigned char*)decoded,sizeof(decoded),&bytes);size_t frames=bytes/4,at=(size_t)(write_at%DJ_STREAM_FRAMES),first=SDL_min(frames,DJ_STREAM_FRAMES-at);
  if(frames){SDL_LockMutex(t->stream_mutex);memcpy(t->stream_pcm+at*2,decoded,first*4);memcpy(t->stream_pcm,decoded+first*2,(frames-first)*4);t->stream_end+=(long long)frames;SDL_UnlockMutex(t->stream_mutex);}
  if(result!=MPG123_OK&&result!=MPG123_NEW_FORMAT)SDL_Delay(4);else if(ahead>DJ_RATE)SDL_Delay(3);/* riserva tranquilla: lascia lavorare gli altri */
 }
 mpg123_close(m);mpg123_delete(m);return 0;
}
static int stream_prepare(Track *t){if(t->stream_thread)return 1;t->stream_pcm=calloc(DJ_STREAM_FRAMES*2,sizeof(int16_t));t->stream_mutex=SDL_CreateMutex();if(!t->stream_pcm||!t->stream_mutex)return 0;t->stream_start=t->stream_end=t->stream_request=0;SDL_AtomicSet(&t->stream_stop,0);t->stream_thread=SDL_CreateThread(stream_worker,"mp3-stream",t);return t->stream_thread!=NULL;}
static inline float track_sample(const Track *t,size_t frame,int channel){long long f=(long long)frame;if(f<t->stream_start||f>=t->stream_end)return 0.f;size_t at=(size_t)(f%DJ_STREAM_FRAMES);return t->stream_pcm[at*2+(size_t)channel];}
#else
static inline float track_sample(const Track *t,size_t frame,int channel){return t->mono?t->pcm[frame]:t->pcm[frame*2+(size_t)channel];}
#endif
void track_free(Track *t){if(t){
#ifdef __PSP__
 if(t->stream_thread){SDL_AtomicSet(&t->stream_stop,1);SDL_WaitThread(t->stream_thread,NULL);}
 if(t->stream_mutex)SDL_DestroyMutex(t->stream_mutex);
 free(t->stream_pcm);
#endif
 free(t->pcm);free(t->cover);free(t);}}
static uint32_t id3_syncsafe(const unsigned char *p){return ((uint32_t)(p[0]&127)<<21)|((uint32_t)(p[1]&127)<<14)|((uint32_t)(p[2]&127)<<7)|(p[3]&127);}
static uint32_t id3_be32(const unsigned char *p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static int image_bytes_valid(const unsigned char *p,size_t n){return n>=8&&((!memcmp(p,"\x89PNG\r\n\x1a\n",8))||(n>=3&&p[0]==0xff&&p[1]==0xd8&&p[2]==0xff)||(n>=2&&p[0]=='B'&&p[1]=='M'));}
static void set_cover(Track *t,const unsigned char *bytes,size_t size){if(!t->cover&&size<=COVER_LIMIT&&image_bytes_valid(bytes,size)){t->cover=malloc(size);if(t->cover){memcpy(t->cover,bytes,size);t->cover_size=size;}}}
static void read_sidecar(Track *t,const char *path){
 char candidate[1100];const char *dot=strrchr(path,'.');int stem=dot?(int)(dot-path):(int)strlen(path);static const char *exts[]={".jpg",".jpeg",".png",".bmp"};
 for(size_t i=0;i<sizeof(exts)/sizeof(exts[0])&&!t->cover;i++){int n=snprintf(candidate,sizeof(candidate),"%.*s%s",stem,path,exts[i]);if(n<0||n>=(int)sizeof(candidate))continue;FILE *f=fopen(candidate,"rb");if(!f)continue;if(fseek(f,0,SEEK_END)){fclose(f);continue;}long size=ftell(f);if(size<=0||size>(long)COVER_LIMIT||fseek(f,0,SEEK_SET)){fclose(f);continue;}unsigned char *data=malloc((size_t)size);if(data&&fread(data,1,(size_t)size,f)==(size_t)size)set_cover(t,data,(size_t)size);free(data);fclose(f);}
}
static void read_embedded_cover(Track *t,const char *path){
 FILE *f=fopen(path,"rb");if(!f)return;unsigned char head[10];if(fread(head,1,sizeof(head),f)!=sizeof(head)||memcmp(head,"ID3",3)){fclose(f);return;}
 int version=head[3],flags=head[5];uint32_t tag_size=id3_syncsafe(head+6);if(version<2||version>4||tag_size>COVER_LIMIT){fclose(f);return;}
 unsigned char *tag=malloc(tag_size);if(!tag){fclose(f);return;}if(fread(tag,1,tag_size,f)!=tag_size){free(tag);fclose(f);return;}fclose(f);
 size_t pos=0;if(flags&0x40){if(version==3&&tag_size>=4)pos=4+id3_be32(tag);else if(version==4&&tag_size>=4)pos=id3_syncsafe(tag);else{free(tag);return;}}
 while(pos<tag_size){size_t header_size=version==2?6:10;if(tag_size-pos<header_size)break;const unsigned char *frame=tag+pos;int blank=1;for(size_t k=0;k<(version==2?3:4);k++)if(frame[k])blank=0;if(blank)break;
  uint32_t frame_size=version==2?((uint32_t)frame[3]<<16)|((uint32_t)frame[4]<<8)|frame[5]:version==4?id3_syncsafe(frame+4):id3_be32(frame+4);pos+=header_size;if(frame_size>tag_size-pos)break;
  int apic=version==2?!memcmp(frame,"PIC",3):!memcmp(frame,"APIC",4);if(apic&&frame_size>=5){const unsigned char *q=tag+pos,*end=q+frame_size;int encoding=*q++;if(version==2){if(end-q<4)goto next_frame;q+=3;q++;}else{while(q<end&&*q)q++;if(q>=end)goto next_frame;q++;if(q>=end)goto next_frame;q++;}
   if(encoding==1||encoding==2){while(q+1<end&&(q[0]||q[1]))q+=2;if(q+1<end)q+=2;}else{while(q<end&&*q)q++;if(q<end)q++;}
   if(q<end)set_cover(t,q,(size_t)(end-q));
   if(t->cover)break;
  }
 next_frame:pos+=frame_size;
 }
 free(tag);
}
static void find_track_cover(Track *t,const char *path){read_embedded_cover(t,path);if(!t->cover)read_sidecar(t,path);}
static void progress_set(SDL_atomic_t *progress,int value){if(progress)SDL_AtomicSet(progress,value);}
#define ENV_HOP 441
#define FOLD_BINS 48
/* Un campione del volume: contano soprattutto i bassi, dove sta la cassa. */
static inline float env_sample(float *low,float left,float right){float x=(left+right)/65536.f;*low+=.02f*(x-*low);return .75f*fabsf(*low)+.25f*fabsf(x);}
/* Piega il brano su una battuta sola: se il periodo e' giusto i colpi cadono tutti nello stesso punto. */
static float fold(const float *env,size_t from,size_t to,double period,float *bins){
 memset(bins,0,FOLD_BINS*sizeof(float));double phase=fmod((double)from,period)/period*FOLD_BINS,step=FOLD_BINS/period;float sum=0;
 for(size_t i=from;i<to;i++){int k=(int)phase;float f=(float)(phase-k);if(k>=FOLD_BINS)k=0;bins[k]+=env[i]*(1-f);bins[k+1<FOLD_BINS?k+1:0]+=env[i]*f;sum+=env[i];phase+=step;if(phase>=FOLD_BINS)phase-=FOLD_BINS;}
 float mean=sum/FOLD_BINS,score=0;for(int k=0;k<FOLD_BINS;k++)score+=(bins[k]-mean)*(bins[k]-mean);return score;
}
int audio_beatgrid(float *env,size_t count,float *bpm,float *beat){
 *bpm=*beat=0;if(count<400)return 0;
 /* Restano solo gli aumenti di volume, cioe' gli attacchi dei colpi. */
 float prior=logf(1+6*env[0]),mean=0;env[0]=0;for(size_t i=1;i<count;i++){float v=logf(1+6*env[i]);env[i]=fmaxf(0,v-prior);prior=v;mean+=env[i];}mean/=count;
 /* Stima grossolana: il ritmo giusto si ripete dopo 1, 2, 3 e 4 battute. */
 enum {LAGS=404};float ac[LAGS+1]={0};size_t limit=count<12000?count:12000,start=(count-limit)/2;
 for(int lag=0;lag<=LAGS;lag++){if(lag&&lag<29)continue;float s=0;for(size_t i=start+lag;i<start+limit;i++)s+=(env[i]-mean)*(env[i-lag]-mean);ac[lag]=s/(limit-lag);}
 if(ac[0]<1e-9f)return 0;
 double period=0;float best=0,strength=0;
 for(float candidate=60;candidate<=200;candidate*=1.004f){float p=6000.f/candidate,s=0;for(int k=1;k<=4;k++){float at=p*k;int j=(int)at;if(j>=LAGS)j=LAGS-1;float f=at-j;if(f>1)f=1;s+=ac[j]*(1-f)+ac[j+1]*f;}
  s/=4*ac[0];float octave=log2f(candidate/122.f)/.55f,score=s*expf(-.5f*octave*octave);if(score>best){best=score;strength=s;period=p;}}
 if(strength<.06f||period<=0)return 0;
 /* Rifinitura: finestre sempre piu' lunghe, cosi' l'errore non si accumula lungo il brano. */
 float bins[FOLD_BINS];size_t window=count<2000?count:2000,centre=count/2;float busiest=-1;
 for(int k=0;k<8;k++){size_t from=(count-window)*k/7;float s=fold(env,from,from+window,period,bins);if(s>busiest){busiest=s;centre=from+window/2;}}
 for(int first=1;;first=0){
  size_t from=centre>window/2?centre-window/2:0;if(from+window>count)from=count-window;
  double step=.02*period/window,top=period;int reach=first?9:4,winner=0;float score[19];
  for(int k=-reach;k<=reach;k++){score[k+reach]=fold(env,from,from+window,period*(1+k*step),bins);if(score[k+reach]>score[winner+reach])winner=k;}
  double shift=winner;if(abs(winner)<reach){float l=score[winner+reach-1],c=score[winner+reach],r=score[winner+reach+1],d=l-2*c+r;if(d<0)shift+=.5*(l-r)/d;}
  top=period*(1+shift*step);period=top;if(window==count)break;window=window*2<count?window*2:count;
 }
 fold(env,0,count,period,bins);int peak=0;float smooth[FOLD_BINS];for(int k=0;k<FOLD_BINS;k++)smooth[k]=bins[(k+FOLD_BINS-1)%FOLD_BINS]+2*bins[k]+bins[(k+1)%FOLD_BINS];for(int k=1;k<FOLD_BINS;k++)if(smooth[k]>smooth[peak])peak=k;
 float l=smooth[(peak+FOLD_BINS-1)%FOLD_BINS],c=smooth[peak],r=smooth[(peak+1)%FOLD_BINS],d=l-2*c+r;double at=peak+(d<0?.5*(l-r)/d:0);if(at<0)at+=FOLD_BINS;
 *bpm=(float)(6000./period);*beat=(float)(at/FOLD_BINS*period*ENV_HOP);return 1;
}
#ifndef __PSP__
static void analyze(Track *t,SDL_atomic_t *progress){
 size_t count=t->frames/ENV_HOP;if(count<1)return;float *env=calloc(count,sizeof(float)),low=0;if(!env)return;
 size_t bin=0,next=t->frames/DJ_WAVE;
 for(size_t i=0;i<t->frames;i++){
 float l=track_sample(t,i,0),r=track_sample(t,i,1),x=(fabsf(l)+fabsf(r))/65536.f;
 if(i>=next){bin++;next=(size_t)((uint64_t)(bin+1)*t->frames/DJ_WAVE);if(bin>=DJ_WAVE-1){bin=DJ_WAVE-1;next=t->frames;}}if(x>t->wave[bin])t->wave[bin]=x;
 float e=env_sample(&low,l,r);if(i/ENV_HOP<count)env[i/ENV_HOP]+=e/ENV_HOP;
 if(progress&&(i&65535u)==0)progress_set(progress,70+(int)(20.0*i/t->frames));
 }
 progress_set(progress,91);audio_beatgrid(env,count,&t->bpm,&t->beat);free(env);progress_set(progress,99);
}
#endif
#ifndef __PSP__
/* ---- Il brano in memoria ---- */
typedef struct {Track *t;size_t cap,frames;} Store;
static int store_reserve(Store *s,size_t frames){size_t each=s->t->mono?2:4;if(frames>TRACK_LIMIT/each)frames=TRACK_LIMIT/each;void *p=realloc(s->t->pcm,frames*each);if(!p)return 0;s->t->pcm=p;s->cap=frames;return 1;}
static void store_mono(Store *s){int16_t *p=s->t->pcm;for(size_t i=0;i<s->frames;i++)p[i]=(int16_t)((p[i*2]+p[i*2+1])/2);s->t->mono=1;s->cap*=2;}
/* Aggiunge n campioni stereo. Se lo spazio non basta prova in mono. */
static int store_add(Store *s,const int16_t *in,size_t n,char *error,size_t cap){
 while(s->frames+n>s->cap){size_t limit=TRACK_LIMIT/(s->t->mono?2:4);
  if(s->cap<limit&&store_reserve(s,s->frames+n+s->cap/4+DJ_RATE*10))continue;
  if(!s->t->mono&&s->cap){store_mono(s);continue;}
  snprintf(error,cap,s->cap>=limit?tr("Brano troppo lungo: massimo %u minuti"):"Memoria insufficiente per questo brano",(unsigned)(TRACK_LIMIT/2/DJ_RATE/60));return 0;}
 int16_t *p=s->t->pcm;if(s->t->mono)for(size_t i=0;i<n;i++)p[s->frames+i]=(int16_t)((in[i*2]+in[i*2+1])/2);else memcpy(p+s->frames*2,in,n*4);
 s->frames+=n;return 1;
}
static void store_start(Store *s,long long frames){if(frames<=0)frames=DJ_RATE*60;if(frames>(long long)(TRACK_LIMIT/4))s->t->mono=1;if(!store_reserve(s,(size_t)frames+4096)&&!s->t->mono){s->t->mono=1;store_reserve(s,(size_t)frames+4096);}}
/* ---- Cambio di frequenza, per i file che non sono a 44100 ---- */
enum {TAPS=32,PHASES=256};
typedef struct {float *table,*in;size_t have;double at,step;} Resampler;
static int resampler_open(Resampler *r,int rate){
 r->step=(double)rate/DJ_RATE;r->at=0;r->have=TAPS/2;r->table=malloc((PHASES+1)*TAPS*sizeof(float));r->in=calloc((4096+TAPS*2)*2,sizeof(float));if(!r->table||!r->in)return 0;
 double cut=r->step>1?.94/r->step:.94;
 for(int p=0;p<=PHASES;p++){double sum=0;float *k=r->table+p*TAPS;for(int i=0;i<TAPS;i++){double x=i-(TAPS/2-1)-(double)p/PHASES,w=.5+.5*cos(3.141592653589793*x/(TAPS/2));if(fabs(x)>=TAPS/2)w=0;double v=fabs(x)<1e-9?cut:sin(3.141592653589793*x*cut)/(3.141592653589793*x);k[i]=(float)(v*w);sum+=v*w;}for(int i=0;i<TAPS;i++)k[i]=(float)(k[i]/sum);}
 return 1;
}
static void resampler_close(Resampler *r){free(r->table);free(r->in);}
static void to_int(const float *in,int16_t *out,size_t n){for(size_t i=0;i<n;i++)out[i]=(int16_t)lrintf(clamp(in[i]*32768.f,-32768,32767));}
/* Mette i campioni gia' in r->in (r->have) nel brano, alla nostra frequenza. */
static int resample_store(Resampler *r,Store *s,char *error,size_t cap){
 int16_t out[2048];size_t n=0;
 for(;;){size_t base=(size_t)r->at;if(base+TAPS>r->have)break;const float *k=r->table+(int)((r->at-(double)base)*PHASES+.5)*TAPS,*p=r->in+base*2;float l=0,q=0;for(int i=0;i<TAPS;i++){l+=p[i*2]*k[i];q+=p[i*2+1]*k[i];}float v[2]={l,q};to_int(v,out+n*2,2);r->at+=r->step;if(++n==1024){if(!store_add(s,out,n,error,cap))return 0;n=0;}}
 if(n&&!store_add(s,out,n,error,cap))return 0;
 size_t used=(size_t)r->at;if(used>r->have)used=r->have;memmove(r->in,r->in+used*2,(r->have-used)*2*sizeof(float));r->have-=used;r->at-=(double)used;return 1;
}
static void set_cover(Track *t,const unsigned char *bytes,size_t size);
/* WAV, AIFF, FLAC, OGG e OPUS. */
static int decode_source(Store *s,const char *path,char *error,size_t cap,SDL_atomic_t *progress){
 Source *in=source_open(path,error,cap);if(!in)return 0;
 int ok=1,same=source_rate(in)==DJ_RATE;long long total=source_length(in),done=0;Resampler r={0};
 float *buffer=malloc(4096*2*sizeof(float));int16_t *ints=malloc(4096*2*sizeof(int16_t));
 if(!buffer||!ints||(!same&&!resampler_open(&r,source_rate(in)))){snprintf(error,cap,"Memoria insufficiente");ok=0;}
 else store_start(s,(long long)((double)total*DJ_RATE/source_rate(in)));
 while(ok){
  long n=source_read(in,same?buffer:r.in+r.have*2,4096);
  if(n<0){snprintf(error,cap,"File audio rovinato");ok=0;break;}
  if(!n)break;
  done+=n;
  if(same){to_int(buffer,ints,(size_t)n*2);ok=store_add(s,ints,(size_t)n,error,cap);}else{r.have+=(size_t)n;ok=resample_store(&r,s,error,cap);}
  if(progress&&total>0)progress_set(progress,1+(int)(68*done/total>68?68:68*done/total));
 }
 /* Le ultime note restano nel filtro: un po' di silenzio le fa uscire. */
 if(ok&&!same){memset(r.in+r.have*2,0,TAPS*sizeof(float));r.have+=TAPS/2;ok=resample_store(&r,s,error,cap);}
 size_t size;const unsigned char *cover=source_cover(in,&size);if(ok&&cover)set_cover(s->t,cover,size);
 resampler_close(&r);free(buffer);free(ints);source_close(in);return ok;
}
#endif
int audio_supported(const char *name){
#ifdef __PSP__
 static const char *known[]={".mp3"};
#else
 static const char *known[]={".mp3",".wav",".aif",".aiff",".flac",".ogg",".oga",".opus"};
#endif
 const char *dot=strrchr(name,'.');if(!dot||dot==name)return 0;
 for(size_t i=0;i<sizeof(known)/sizeof(known[0]);i++)if(!SDL_strcasecmp(dot,known[i]))return 1;
 return 0;
}
Track *track_decode_progress(const char *path,char *error,size_t cap,SDL_atomic_t *progress){
 int err=0;mpg123_handle *m=NULL;Track *t=calloc(1,sizeof(*t));
#ifndef __PSP__
 Store store={t,0,0};if(t&&source_recognised(path)){if(!decode_source(&store,path,error,cap,progress))goto fail;goto decoded;}
#endif
 m=mpg123_new(NULL,&err);
#ifdef __PSP__
 float *env=NULL,env_low=0;size_t env_count=0,env_at=0,env_hop=0;int wave_bin=0;long long wave_next=0;long long estimated_frames=0;
#endif
 if(!m||!t){snprintf(error,cap,"Memoria insufficiente");goto fail;}
 mpg123_param(m,MPG123_FORCE_RATE,DJ_RATE,0);mpg123_param(m,MPG123_ADD_FLAGS,MPG123_FORCE_STEREO,0);
 mpg123_format_none(m);mpg123_format(m,DJ_RATE,MPG123_STEREO,MPG123_ENC_SIGNED_16);
 if(!mp3_open(m,path)){
 snprintf(error,cap,tr("MP3 non leggibile: %s"),mpg123_strerror(m));goto fail;}
 struct stat file_info;long long file_bytes=stat(path,&file_info)==0?(long long)file_info.st_size:0;unsigned char block[16384] __attribute__((aligned(4)));
#ifdef __PSP__
 env=calloc(18000,sizeof(float));if(!env){snprintf(error,cap,"Memoria insufficiente per analizzare il brano");goto fail;}
 off_t known_frames=mpg123_length(m);
#else
 store_start(&store,(long long)mpg123_length(m));
#endif
 for(;;){size_t bytes=0;int result=mpg123_read(m,block,sizeof(block),&bytes);
 if(bytes){
#ifdef __PSP__
  size_t count=bytes/4;long long source=mpg123_tell_stream(m);long long start_frame=estimated_frames;estimated_frames+=(long long)count;long long byte_pos=source>0?source:0;int fallback_bin=file_bytes>0?(int)(byte_pos*DJ_WAVE/file_bytes):0;
  /* I conti a 64 bit sulla PSP sono lenti: si fanno solo quando si cambia casella. */
  for(size_t q=0;q<count;q++){int16_t *v=(int16_t*)(void*)block+q*2;float amp=(fabsf((float)v[0])+fabsf((float)v[1]))/65536.f;
   if(known_frames<=0)wave_bin=fallback_bin;else if(start_frame+(long long)q>=wave_next){wave_bin=(int)((start_frame+(long long)q)*DJ_WAVE/known_frames);wave_next=((long long)(wave_bin+1)*known_frames+DJ_WAVE-1)/DJ_WAVE;}
   int bin=wave_bin<0?0:wave_bin>=DJ_WAVE?DJ_WAVE-1:wave_bin;if(amp>t->wave[bin])t->wave[bin]=amp;
   float e=env_sample(&env_low,v[0],v[1]);if(env_at<18000){env[env_at]+=e/441.f;env_count=env_at+1;}if(++env_hop==441){env_hop=0;env_at++;}}
#else
  if(!store_add(&store,(const int16_t*)(void*)block,bytes/4,error,cap))goto fail;
#endif
 }
 if(progress&&file_bytes>0){long long source=mpg123_tell_stream(m);if(source>0){int percent=1+(int)(source*68/file_bytes);if(percent>69)percent=69;if(percent>SDL_AtomicGet(progress))progress_set(progress,percent);}}
 if(result==MPG123_NEW_FORMAT){long rate;int channels,encoding;mpg123_getformat(m,&rate,&channels,&encoding);if(rate!=DJ_RATE||channels!=2||encoding!=MPG123_ENC_SIGNED_16){snprintf(error,cap,"Formato audio non supportato");goto fail;}}
 else if(result==MPG123_DONE)break;else if(result!=MPG123_OK){snprintf(error,cap,tr("MP3 danneggiato: %s"),mpg123_strerror(m));goto fail;}
 }
#ifdef __PSP__
 t->frames=(size_t)estimated_frames;
#else
decoded:
 t->frames=store.frames;if(t->frames>1)store_reserve(&store,t->frames);
#endif
 if(t->frames<2){snprintf(error,cap,"Il file non contiene audio");goto fail;}
 snprintf(t->path,sizeof(t->path),"%s",path);const char *name=strrchr(path,'/');snprintf(t->name,sizeof(t->name),"%.255s",name?name+1:path);
 find_track_cover(t,path);progress_set(progress,70);
#ifdef __PSP__
 audio_beatgrid(env,env_count,&t->bpm,&t->beat);free(env);env=NULL;
#else
 analyze(t,progress);
#endif
 if(m)mpg123_delete(m);
 progress_set(progress,100);return t;
fail:
#ifdef __PSP__
 free(env);
#endif
 if(m)mpg123_delete(m);
 track_free(t);return NULL;
}
Track *track_decode(const char *path,char *error,size_t cap){return track_decode_progress(path,error,cap,NULL);}
void audio_lock(Audio *a){if(a->device)SDL_LockAudioDevice(a->device);}
void audio_unlock(Audio *a){if(a->device)SDL_UnlockAudioDevice(a->device);}
void audio_seek(AudioDeck *d,double frame){if(!d->track)return;d->position=fmax(0,fmin(frame,d->track->frames-1));memset(d->low,0,sizeof(d->low));memset(d->high,0,sizeof(d->high));if(d->echo_out<=0)memset(d->delay,0,sizeof(d->delay));memset(d->filter_state,0,sizeof(d->filter_state));d->scratch_target=d->position;}
void audio_scratch_begin(AudioDeck *d){if(!d->track)return;d->scratching=1;d->echo_out=0;d->scratch_target=d->position;d->scratch_speed=0;}
void audio_scratch_move(AudioDeck *d,double frames){if(!d->track||!d->scratching||!isfinite(frames))return;d->scratch_target=fmax(0,fmin(d->scratch_target+frames,d->track->frames-2));}
void audio_scratch_end(AudioDeck *d){if(!d->scratching)return;d->position=d->scratch_target;d->scratching=0;d->scratch_speed=0;/* il loop resta, e si torna dentro */if(d->loop&&d->loop_end>d->loop_start&&d->position>=d->loop_end)d->position=d->loop_start+fmod(d->position-d->loop_start,d->loop_end-d->loop_start);}
void audio_echo_out(AudioDeck *d){
 if(!d->track||!d->playing)return;
 double beat=60./((d->track->bpm>0?d->track->bpm:120)*fmax(.25,d->pitch))*DJ_RATE,tap=beat;while(tap>=DJ_RATE-1)tap*=.5;
 d->echo_tap=(size_t)tap;d->echo_out=d->echo_length=(int)fmin(beat*8,DJ_RATE*5.);d->playing=d->loop=0;
}
void audio_fx_reset(AudioDeck *d){d->delay_on=d->fx=0;d->filter=0;memset(d->delay,0,sizeof(d->delay));memset(d->filter_state,0,sizeof(d->filter_state));}
void audio_fx_toggle(AudioDeck *d,int effect){
 d->fx_enabled=1;
 static const int masks[8]={0,0,0,DJ_FX_DRIVE,DJ_FX_CRUSH,DJ_FX_TREMOLO,DJ_FX_FLANGER,DJ_FX_REVERB};
 if(effect==0)d->delay_on=!d->delay_on;
 else if(effect==1)d->filter=d->filter>0?0:.8f;
 else if(effect==2)d->filter=d->filter<0?0:-.8f;
 else if(effect>=3&&effect<8)d->fx^=masks[effect];
}
int audio_fx_active(const AudioDeck *d,int effect){static const int masks[8]={0,0,0,DJ_FX_DRIVE,DJ_FX_CRUSH,DJ_FX_TREMOLO,DJ_FX_FLANGER,DJ_FX_REVERB};return effect==0?d->delay_on:effect==1?d->filter>0:effect==2?d->filter<0:effect>=3&&effect<8?(d->fx&masks[effect])!=0:0;}

Track *audio_install(Audio *a,int i,Track *t){
#ifdef __PSP__
 if(t&&!stream_prepare(t)){track_free(t);t=NULL;}
#endif
 audio_lock(a);AudioDeck *d=&a->deck[i];Track *old=d->track;d->track=t;d->position=d->cue=0;d->loop=d->playing=d->scratching=d->echo_out=0;d->grain=d->grain_old=0;d->grain_left=d->grain_fade=0;for(int j=0;j<DJ_PADS;j++)d->hot[j]=-1;audio_seek(d,0);audio_unlock(a);return old;}
int audio_sampler_capture(Audio *a,int pad,int deck,char *error,size_t cap){
 audio_lock(a);AudioDeck *d=&a->deck[deck];Track *t=d->track;size_t start=(size_t)d->position;
 if(!t||start>=t->frames){audio_unlock(a);snprintf(error,cap,"Carica un brano prima di campionare");return 0;}
 size_t n=t->frames-start;if(n>DJ_RATE*2)n=DJ_RATE*2;
#ifdef __PSP__
 char source[1024];snprintf(source,sizeof(source),"%s",t->path);
#endif
 audio_unlock(a);
 int16_t *pcm=malloc(n*4);if(!pcm){snprintf(error,cap,"Memoria insufficiente");return 0;}
 /* Track ownership changes only on the UI thread, where this function runs. */
#ifdef __PSP__
 int err=0;mpg123_handle *m=mpg123_new(NULL,&err);if(!m){free(pcm);snprintf(error,cap,"Impossibile inizializzare il decoder campioni");return 0;}stream_configure(m);if(mpg123_open(m,source)!=MPG123_OK||mpg123_seek(m,(off_t)start,SEEK_SET)<0){mpg123_delete(m);free(pcm);snprintf(error,cap,"Impossibile leggere il punto del campione");return 0;}size_t used=0;while(used<n*4){size_t bytes=0;int result=mpg123_read(m,(unsigned char*)pcm+used,n*4-used,&bytes);used+=bytes;if(result==MPG123_DONE)break;if(result!=MPG123_OK&&result!=MPG123_NEW_FORMAT){mpg123_delete(m);free(pcm);snprintf(error,cap,"Errore durante il caricamento del campione");return 0;}}mpg123_delete(m);if(used<4){free(pcm);snprintf(error,cap,"Campione vuoto");return 0;}n=used/4;
#else
 for(size_t i=0;i<n;i++)for(int c=0;c<2;c++)pcm[i*2+(size_t)c]=(int16_t)track_sample(t,start+i,c);
#endif
 audio_lock(a);Sampler *s=&a->sample[pad];int16_t *old=s->pcm;s->pcm=pcm;s->frames=n;s->position=0;s->playing=1;audio_unlock(a);free(old);return 1;
}
/* Filtro a due poli che si puo' muovere mentre suona (forma TPT). Ritorna i bassi, in *high gli alti. */
typedef struct {float a1,a2,a3,k;} Svf;
static Svf svf_make(float cutoff,float k){float g=tanf(3.14159265f*fminf(cutoff,20000)/DJ_RATE);Svf f;f.k=k;f.a1=1/(1+g*(g+k));f.a2=g*f.a1;f.a3=g*f.a2;return f;}
static inline float svf_run(const Svf *f,float *state,float x,float *high){float v3=x-state[1],v1=f->a1*state[0]+f->a2*v3,v2=state[1]+f->a2*state[0]+f->a3*v3;state[0]=2*v1-state[0];state[1]=2*v2-state[1];*high=x-f->k*v1-v2;return v2;}
#ifndef __PSP__
enum {GRAIN=2205,GRAIN_FADE=441,GRAIN_SEEK=440};
static inline float grain_at(const Track *t,long long f,int c){return f<0||f>=(long long)t->frames?0:track_sample(t,(size_t)f,c);}
/* Sceglie da dove ripartire: il punto che somiglia di piu' a quello che stavamo suonando. */
static void grain_next(AudioDeck *d){
 const Track *t=d->track;long long target=(long long)(d->position+(d->pitch-1)*GRAIN*.5),from=d->grain;int best=0;
 if(llabs(from-(long long)d->position)<=6000){
  float want[GRAIN_FADE/4+1],top=-1e30f;int n=0;for(int i=0;i<GRAIN_FADE;i+=4)want[n++]=grain_at(t,from+i,0)+grain_at(t,from+i,1);
  for(int shift=-GRAIN_SEEK;shift<=GRAIN_SEEK;shift+=4){float dot=0,power=1;for(int i=0;i<n;i++){float v=grain_at(t,target+shift+i*4,0)+grain_at(t,target+shift+i*4,1);dot+=v*want[i];power+=v*v;}float score=dot/sqrtf(power);if(score>top){top=score;best=shift;}}
 }
 d->grain_old=from;d->grain=target+best;d->grain_fade=GRAIN_FADE;d->grain_left=GRAIN;
}
#endif
/* Indietro di n campioni nella coda dell'eco: la Vita non ha la divisione intera, quindi niente resto. */
static inline size_t back(size_t at,size_t n){return at>=n?at-n:at+DJ_RATE-n;}
/* Distorsione morbida: come tanh, ma molto piu' leggera. */
static inline float soft(float x){if(x>=3)return 1;if(x<=-3)return -1;float q=x*x;return x*(27+q)/(27+9*q);}
void audio_render(Audio *a,float *out,size_t frames){
 memset(out,0,frames*2*sizeof(float));float weights[2]={cosf(a->cross*1.570796327f),sinf(a->cross*1.570796327f)};
#ifdef __PSP__
 for(int j=0;j<2;j++){Track *t=a->deck[j].track;if(t&&t->stream_mutex){SDL_LockMutex(t->stream_mutex);t->stream_request=(long long)fmax(0,a->deck[j].position);}}
#endif
 a->peak=0;for(int j=0;j<2;j++)a->deck[j].peak=0;
 Svf sweep[2]={{0}},kill1=svf_make(200,.765f),kill2=svf_make(200,1.848f);
 struct {float alpha,tremolo,tremolo_step,lag,lag_step;size_t echo;} once[2]={{0}};
 for(int j=0;j<2;j++){const AudioDeck *d=&a->deck[j];once[j].echo=(size_t)(clamp(d->delay_seconds,.04f,.95f)*DJ_RATE);if(d->filter!=0){float amount=fabsf(d->filter),cutoff=d->filter>0?18000*powf(150.f/18000,amount):60*powf(7000.f/60,amount);once[j].alpha=1-expf(-6.283185307f*cutoff/DJ_RATE);}}
#ifdef __PSP__
 /* La PSP non ha i numeri doppi in hardware. Quando il brano va dritto si usa un indice intero
    nella cache e la posizione vera si aggiorna solo ogni 32 campioni. */
 struct {int ok,run;size_t at;float frac,pitch;} quick[2]={{0}};
#endif
 for(size_t f=0;f<frames;f++){
#ifdef __PSP__
 if(!(f&31))for(int j=0;j<2;j++){AudioDeck *d=&a->deck[j];Track *t=d->track;if(quick[j].run)d->position+=(double)d->pitch*quick[j].run;quick[j].run=quick[j].ok=0;if(!t||!d->playing||d->scratching||!t->stream_pcm)continue;
  long long p=(long long)d->position;int span=(int)(d->pitch*32)+3;if(p<t->stream_start||p+span>=t->stream_end||p+span>=(long long)t->frames||(d->loop&&p+span>=(long long)d->loop_end))continue;
  quick[j].ok=1;quick[j].at=(size_t)p%DJ_STREAM_FRAMES;quick[j].frac=(float)(d->position-(double)p);quick[j].pitch=d->pitch;}
#endif
 float mix[2]={0},deck_mix[2][2]={{0}};
 for(int j=0;j<2;j++){
 AudioDeck *d=&a->deck[j];Track *t=d->track;int moving=d->playing||d->scratching;if(!t||(!moving&&d->echo_out<=0))continue;
 if(!moving){/* il brano e' fermo: si sente solo la coda dell'eco, che cala */
  size_t tap=(d->delay_at+DJ_RATE-d->echo_tap)%DJ_RATE;float fade=(float)d->echo_out/d->echo_length;
  for(int c=0;c<2;c++){float x=d->delay[tap*2+c];d->delay[d->delay_at*2+c]=x*.72f;x*=fade*d->gain;deck_mix[j][c]+=x;x*=d->volume;if(fabsf(x)>d->peak)d->peak=fabsf(x);mix[c]+=x*weights[j];}
  d->delay_at=(d->delay_at+1)%DJ_RATE;d->echo_out--;continue;
 }
 d->echo_out=0;
 if(!(f&31)&&d->fx_enabled){/* le onde lente si calcolano ogni 32 campioni e in mezzo si va dritti */
  float p=d->fx_phase*6.283185307f,q=(d->fx_phase+32.f/DJ_RATE)*6.283185307f;
  if(d->fx&DJ_FX_TREMOLO){once[j].tremolo=.5f+.5f*sinf(p*6);once[j].tremolo_step=(.5f+.5f*sinf(q*6)-once[j].tremolo)/32;}
  if(d->fx&DJ_FX_FLANGER){once[j].lag=DJ_RATE*(.004f+.002f*sinf(p*.3f));once[j].lag_step=(DJ_RATE*(.004f+.002f*sinf(q*.3f))-once[j].lag)/32;}
 }
 if(!(f&31)){d->sweep_now+=(d->sweep-d->sweep_now)*.12f;float s=d->sweep_now;if(fabsf(s)>.02f)sweep[j]=svf_make(s<0?18000*powf(120.f/18000,-s):20*powf(300,s),.9f);}
 d->kill_now+=((d->kill?1.f:0.f)-d->kill_now)*.003f;d->cut_now+=((d->cut?1.f:0.f)-d->cut_now)*.02f;float amount=clamp((fabsf(d->sweep_now)-.03f)/.05f,0,1);
 int key=0;size_t at=0;float frac=0;double scratch_step=0;
#ifdef __PSP__
 const int16_t *here=NULL,*after=NULL;if(quick[j].ok){size_t n=quick[j].at+1;if(n>=DJ_STREAM_FRAMES)n=0;here=t->stream_pcm+quick[j].at*2;after=t->stream_pcm+n*2;frac=quick[j].frac;}else
#endif
 {
 if(d->scratching){scratch_step=fmax(-8,fmin(8,(d->scratch_target-d->position)*.008));d->scratch_speed=scratch_step;d->position=fmax(0,fmin(d->position+scratch_step,t->frames-2));}
 if(d->loop&&!d->scratching&&d->position>=d->loop_end)d->position=d->loop_start+fmod(d->position-d->loop_start,d->loop_end-d->loop_start);
 if(d->position>=t->frames-1){d->playing=0;continue;}
 at=(size_t)d->position;frac=(float)(d->position-at);
#ifndef __PSP__
 key=d->keylock&&!d->scratching;
 if(key){if(llabs(d->grain-(long long)d->position)>6000)grain_next(d);else if(d->grain_left<=0){if(fabsf(d->pitch-1)<.0005f)d->grain_left=GRAIN;else grain_next(d);}}
#endif
 }
 for(int c=0;c<2;c++){
 float x;
#ifndef __PSP__
 if(key){x=grain_at(t,d->grain,c);if(d->grain_fade>0){float k=(float)d->grain_fade/GRAIN_FADE;x=x*(1-k)+grain_at(t,d->grain_old,c)*k;}x/=32768.f;}else
#else
 if(here)x=(here[c]*(1-frac)+after[c]*frac)*(1/32768.f);else
#endif
 x=(track_sample(t,at,c)*(1-frac)+track_sample(t,at+1,c)*frac)/32768.f;
 d->low[c]+=.028f*(x-d->low[c]);d->high[c]+=.30f*(x-d->high[c]);
 float low=d->low[c],high=x-d->high[c],mid=x-low-high;
 x=low*d->eq[0]+mid*d->eq[1]+high*d->eq[2];
 if(d->kill_now>.001f){float high,low;low=svf_run(&kill1,d->kill_state[c],x,&high);low=svf_run(&kill2,d->kill_state[c]+2,high,&high);(void)low;x+=(high-x)*d->kill_now;}
 if(amount>0){float high,low=svf_run(&sweep[j],d->sweep_state[c],x,&high);x+=((d->sweep_now<0?low:high)-x)*amount;}
 float dry=x;
 if(d->scratching&&fabsf((float)scratch_step)<.015f)dry=x=0;
 if(!d->fx_enabled||(DJ_LIGHT&&!d->fx&&!d->delay_on&&d->filter==0))d->delay[d->delay_at*2+c]=x;
 else{
 if(d->filter!=0){float alpha=once[j].alpha;d->filter_state[c]+=alpha*(x-d->filter_state[c]);x=d->filter>0?d->filter_state[c]:x-d->filter_state[c];}
 if(d->fx&DJ_FX_DRIVE)x=soft(x*5)*.65f;
 if(d->fx&DJ_FX_CRUSH)x=roundf(x*16)/16;
 if(d->fx&DJ_FX_TREMOLO)x*=once[j].tremolo;
 size_t tap=back(d->delay_at,once[j].echo);
 float echo=d->delay[tap*2+c];
 if(d->fx&DJ_FX_FLANGER){float lag=once[j].lag;size_t f1=back(d->delay_at,(size_t)lag),f2=back(f1,1);float phase=lag-floorf(lag);x=.65f*x+.5f*(d->delay[f1*2+c]*(1-phase)+d->delay[f2*2+c]*phase);}
 if(d->fx&DJ_FX_REVERB){static const unsigned taps[2][4]={{3131,4983,7629,10098},{3439,5292,7937,10407}};float room=0;for(int k=0;k<4;k++){size_t at=back(d->delay_at,taps[c][k]);room+=d->delay[at*2+c]*.16f;}x+=room;}
 d->delay[d->delay_at*2+c]=clamp(x+echo*clamp(d->feedback,0,.8f),-1,1);
 if(d->delay_on)x=.7f*x+.75f*echo;
 if(d->filter!=0||d->fx||d->delay_on)x=dry*(1-d->wet)+x*d->wet;
 }
 x*=d->gain;deck_mix[j][c]+=x;x*=d->volume*(1-d->cut_now);if(fabsf(x)>d->peak)d->peak=fabsf(x);mix[c]+=x*weights[j];
 }
 if(++d->delay_at>=DJ_RATE)d->delay_at=0;
 once[j].tremolo+=once[j].tremolo_step;once[j].lag+=once[j].lag_step;d->fx_phase+=1.f/DJ_RATE;if(d->fx_phase>100)d->fx_phase-=100;if(key){d->grain++;d->grain_old++;d->grain_left--;if(d->grain_fade>0)d->grain_fade--;}
#ifdef __PSP__
 if(quick[j].ok){quick[j].run++;quick[j].frac+=quick[j].pitch;while(quick[j].frac>=1){quick[j].frac-=1;if(++quick[j].at>=DJ_STREAM_FRAMES)quick[j].at=0;}}else
#endif
 if(!d->scratching)d->position+=d->pitch;
 }
 for(int j=0;j<DJ_PADS;j++){Sampler *s=&a->sample[j];if(!s->playing||!s->pcm)continue;size_t at=(size_t)s->position;if(at>=s->frames){s->playing=0;continue;}mix[0]+=s->pcm[2*at]/32768.f*.5f;mix[1]+=s->pcm[2*at+1]/32768.f*.5f;s->position++;}
 /* Limitatore: quando il suono si accumula abbassa tutto un attimo, invece di tagliare le punte. */
 float loud=fmaxf(fabsf(mix[0]),fabsf(mix[1]))*a->master;a->limit+=(1-a->limit)*.0001f;if(loud*a->limit>.98f)a->limit=.98f/loud;
 float master[2]={clamp(mix[0]*a->master*a->limit,-1,1),clamp(mix[1]*a->master*a->limit,-1,1)};if(a->split_cue){float cue=clamp((deck_mix[a->cue_deck][0]+deck_mix[a->cue_deck][1])*.5f,-1,1);float mono=clamp((master[0]+master[1])*.5f,-1,1);out[f*2]=mono;out[f*2+1]=clamp((cue*(1-a->cue_mix)+mono*a->cue_mix)*a->cue_volume,-1,1);}else{out[f*2]=master[0];out[f*2+1]=master[1];}for(int c=0;c<2;c++)if(fabsf(master[c])>a->peak)a->peak=fabsf(master[c]);
 if(a->recording){size_t next=(a->record_write+1)%DJ_RECORD_RING;/* riserva piena: si perde un attimo, ma la serata continua */if(next==__atomic_load_n(&a->record_read,__ATOMIC_ACQUIRE))a->record_lost++;else{for(int c=0;c<2;c++)a->record[a->record_write*2+c]=(int16_t)(master[c]*32767);__atomic_store_n(&a->record_write,next,__ATOMIC_RELEASE);a->record_total++;}}
 }
#ifdef __PSP__
 for(int j=0;j<2;j++)if(quick[j].run)a->deck[j].position+=(double)a->deck[j].pitch*quick[j].run;
 for(int j=1;j>=0;j--){Track *t=a->deck[j].track;if(t&&t->stream_mutex)SDL_UnlockMutex(t->stream_mutex);}
#endif
}
static void callback(void *userdata,Uint8 *bytes,int len){
#ifdef __vita__
 /* L'audio ha un core tutto suo: la grafica sta sul primo, il caricamento dei brani sul terzo. */
 static int placed;if(!placed){placed=1;sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(),SCE_KERNEL_CPU_MASK_USER_1);}
#endif
 audio_render(userdata,(float*)bytes,(size_t)len/(2*sizeof(float)));
}
int audio_init(Audio *a,const char *device){
 memset(a,0,sizeof(*a));a->cross=.5f;a->master=.8f;a->limit=1;a->cue_volume=.8f;a->cue_mix=0;for(int i=0;i<2;i++){AudioDeck *d=&a->deck[i];d->pitch=d->gain=d->volume=1;d->wet=.5f;d->feedback=.35f;d->delay_seconds=1.f/3;d->fx_enabled=1;for(int k=0;k<3;k++)d->eq[k]=1;for(int k=0;k<DJ_PADS;k++)d->hot[k]=-1;}
 if(mpg123_init()!=MPG123_OK)return 0;
 SDL_AudioSpec want={0};want.freq=DJ_RATE;want.format=AUDIO_F32SYS;want.channels=2;want.samples=1024;want.callback=callback;want.userdata=a;
 a->device=SDL_OpenAudioDevice(device,0,&want,NULL,0);if(!a->device)return 0;SDL_PauseAudioDevice(a->device,0);return 1;
}
void audio_close(Audio *a){if(a->device)SDL_CloseAudioDevice(a->device);for(int i=0;i<2;i++)track_free(a->deck[i].track);for(int i=0;i<DJ_PADS;i++)free(a->sample[i].pcm);mpg123_exit();}
