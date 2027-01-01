#include "record.h"
#include "lang.h"
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
/* Sulle console la cartella del programma e' in sola lettura: si salva fra i dati. */
#ifdef __vita__
#include <psp2/appmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/rtc.h>
#define RECORD_DIR "ux0:/data/vitadj/recordings"
#elif defined(__PSP__) && !defined(__linux__)
#include <pspiofilemgr.h>
#include <pspthreadman.h>
#include <psprtc.h>
#define RECORD_DIR "ms0:/PSP/GAME/VitaDJ/recordings"
#else
#include <sys/statvfs.h>
#define RECORD_DIR "recordings"
#endif
#define MP3_KBPS 192
#define CHUNK 2304            /* due blocchi MP3 */
#define KEEP_FREE_MB 30       /* lo spazio che si lascia alla console */
#ifndef RECORD_WAV_LIMIT      /* le prove ne danno uno piccolo */
/* Oltre i 4 GB un WAV non puo' andare, e la PSP si confonde dopo 2 GB (3 ore e 20): si continua in un altro file. */
#define RECORD_WAV_LIMIT (sizeof(long)>4?4290000000ull:2100000000ull)
#endif

/* ---- MP3: libmp3lame. Sulla Vita e' dentro il programma, sul PC si usa quella del sistema se c'e'. ---- */
static struct {
 void *(*init)(void);int (*rate)(void*,int),(*channels)(void*,int),(*kbps)(void*,int),(*quality)(void*,int),(*tag)(void*,int),(*ready)(void*);
 int (*encode)(void*,short*,int,unsigned char*,int),(*flush)(void*,unsigned char*,int),(*close)(void*);
} lame;
#ifdef __vita__
void *lame_init(void);int lame_set_in_samplerate(void*,int);int lame_set_num_channels(void*,int);int lame_set_brate(void*,int);int lame_set_quality(void*,int);int lame_set_bWriteVbrTag(void*,int);int lame_init_params(void*);
int lame_encode_buffer_interleaved(void*,short*,int,unsigned char*,int);int lame_encode_flush(void*,unsigned char*,int);int lame_close(void*);
static int lame_find(void){lame.init=lame_init;lame.rate=lame_set_in_samplerate;lame.channels=lame_set_num_channels;lame.kbps=lame_set_brate;lame.quality=lame_set_quality;lame.tag=lame_set_bWriteVbrTag;lame.ready=lame_init_params;lame.encode=lame_encode_buffer_interleaved;lame.flush=lame_encode_flush;lame.close=lame_close;return 1;}
#elif defined(__PSP__) || defined(RECORD_ONLY_WAV)
static int lame_find(void){return 0;}
#else
static int lame_find(void){
 static int found=-1;if(found>=0)return found;
 void *lib=SDL_LoadObject("libmp3lame.so.0");found=0;if(!lib)return 0;
 static const char *const names[]={"lame_init","lame_set_in_samplerate","lame_set_num_channels","lame_set_brate","lame_set_quality","lame_set_bWriteVbrTag","lame_init_params","lame_encode_buffer_interleaved","lame_encode_flush","lame_close"};
 void *f[10];for(int i=0;i<10;i++)if(!(f[i]=SDL_LoadFunction(lib,names[i])))return 0;
 memcpy(&lame,f,sizeof(lame));return found=1;
}
#endif
static void *lame_open(void){
 if(!lame_find())return NULL;
 void *l=lame.init();if(!l)return NULL;
 /* Qualita' 7: la piu' leggera che suona ancora bene; a 192 kbit la differenza non si sente. */
 lame.rate(l,DJ_RATE);lame.channels(l,2);lame.kbps(l,MP3_KBPS);lame.quality(l,7);lame.tag(l,0);
 if(lame.ready(l)<0){lame.close(l);return NULL;}
 return l;
}

/* ---- Il file ---- */
static void word(FILE *f,uint32_t x,int n){for(int i=0;i<n;i++)fputc((int)((x>>(i*8))&255),f);}
static void header(FILE *f,uint32_t n){fseek(f,0,SEEK_SET);fwrite("RIFF",1,4,f);word(f,36+n,4);fwrite("WAVEfmt ",1,8,f);word(f,16,4);word(f,1,2);word(f,2,2);word(f,DJ_RATE,4);word(f,DJ_RATE*4,4);word(f,4,2);word(f,16,2);fwrite("data",1,4,f);word(f,n,4);fseek(f,0,SEEK_END);}
static int open_part(Recording *r){
 const char *kind=r->mp3?"mp3":"wav";
 if(r->part>1)snprintf(r->path,sizeof(r->path),"%s-%d.%s",r->base,r->part,kind);else snprintf(r->path,sizeof(r->path),"%s.%s",r->base,kind);
 r->file=fopen(r->path,"wbx");r->bytes=0;if(r->file&&!r->mp3)header(r->file,0);return r->file!=NULL;
}
/* Dopo questo, anche se si spegne tutto, quello che c'e' nel file si riascolta. */
static int make_safe(Recording *r){
 if(!r->mp3)header(r->file,(uint32_t)r->bytes);
 if(fflush(r->file)||ferror(r->file))return 0;
#if defined(__PSP__) && !defined(__linux__)
 sceIoSync("ms0:",0);
#else
 fsync(fileno(r->file));
#endif
 return 1;
}
/* Se la console si e' addormentata il file aperto non vale piu': si riapre e si continua da dove si era. */
static int reopen(Recording *r){if(r->file)fclose(r->file);r->file=fopen(r->path,"r+b");if(!r->file)return 0;return !fseek(r->file,r->mp3?0:(long)(44+r->bytes),r->mp3?SEEK_END:SEEK_SET);}
static int put(Recording *r,const void *data,size_t n){
 if(!n)return 1;
 if(!r->mp3&&r->bytes+n>RECORD_WAV_LIMIT){if(!make_safe(r)||fclose(r->file)){r->file=NULL;return 0;}r->part++;if(!open_part(r))return 0;}
 for(int tries=0;tries<2;tries++){if(r->file&&fwrite(data,1,n,r->file)==n&&!fflush(r->file)){r->bytes+=n;return 1;}if(!tries&&!reopen(r))return 0;}
 return 0;
}
static int free_space(void){
#ifdef __vita__
 uint64_t all=0,left=0;return sceAppMgrGetDevInfo("ux0:",&all,&left)<0?-1:(int)(left>>20);
#elif defined(__PSP__) && !defined(__linux__)
 struct {unsigned int max_clusters,free_clusters,max_sectors,sector_size,sector_count;} info;void *where=&info;memset(&info,0,sizeof(info));
 return sceIoDevctl("ms0:",0x02425818,&where,sizeof(where),NULL,0)<0?-1:(int)((unsigned long long)info.free_clusters*info.sector_count*info.sector_size>>20);
#else
 struct statvfs v;return statvfs(RECORD_DIR,&v)?-1:(int)(((unsigned long long)v.f_bavail*v.f_frsize)>>20);
#endif
}

/* ---- Il filo che codifica e scrive ---- */
static int recorder(void *data){
 Recording *r=data;Audio *a=r->audio;int ok=1;Uint32 safe=SDL_GetTicks();
#ifdef __vita__
 /* Col nucleo dei caricamenti, ma davanti a loro: la registrazione non puo' aspettare. */
 sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(),SCE_KERNEL_CPU_MASK_USER_2);
#elif defined(__PSP__) && !defined(__linux__)
 sceKernelChangeThreadPriority(sceKernelGetThreadId(),30);/* fra la musica (28) e lo schermo (32) */
#endif
 static int16_t pcm[CHUNK*2];static unsigned char out[CHUNK*2+7200];
 for(;;){
  int last=SDL_AtomicGet(&r->stop);
  size_t write=__atomic_load_n(&a->record_write,__ATOMIC_ACQUIRE),read=a->record_read,ready=(write+DJ_RECORD_RING-read)%DJ_RECORD_RING;
  if(ready>=CHUNK||(last&&ready)){
   size_t n=ready<CHUNK?ready:CHUNK;for(size_t i=0;i<n;i++){size_t k=(read+i)%DJ_RECORD_RING;pcm[i*2]=a->record[k*2];pcm[i*2+1]=a->record[k*2+1];}
   __atomic_store_n(&a->record_read,(read+n)%DJ_RECORD_RING,__ATOMIC_RELEASE);
   if(ok){if(r->mp3){int k=lame.encode(r->lame,pcm,(int)n,out,sizeof(out));ok=k>=0&&put(r,out,(size_t)k);}else ok=put(r,pcm,n*4);if(!ok)SDL_AtomicSet(&r->failed,RECORD_ERROR);}
  }else if(last)break;else SDL_Delay(8);
  if(ok&&SDL_GetTicks()-safe>=5000){
   safe=SDL_GetTicks();if(!make_safe(r)&&!reopen(r)){ok=0;SDL_AtomicSet(&r->failed,RECORD_ERROR);}
   int mb=free_space();SDL_AtomicSet(&r->free_mb,mb);if(mb>=0&&mb<KEEP_FREE_MB)SDL_AtomicSet(&r->failed,RECORD_FULL);
  }
 }
 if(ok&&r->mp3){int k=lame.flush(r->lame,out,sizeof(out));ok=k>=0&&put(r,out,(size_t)k);}
 if(ok)ok=make_safe(r);
 if(r->file&&fclose(r->file))ok=0;
 r->file=NULL;return ok;
}
/* L'ora dell'orologio della console: la sua libreria C non conosce il fuso e darebbe quella di Londra. */
static struct tm local_now(void){
#ifdef __vita__
 SceDateTime t;sceRtcGetCurrentClockLocalTime(&t);
#elif defined(__PSP__) && !defined(__linux__)
 ScePspDateTime t;sceRtcGetCurrentClockLocalTime(&t);
#else
 time_t now=time(NULL);return *localtime(&now);
#endif
#if defined(__vita__) || (defined(__PSP__) && !defined(__linux__))
 struct tm out={0};out.tm_year=t.year-1900;out.tm_mon=t.month-1;out.tm_mday=t.day;out.tm_hour=t.hour;out.tm_min=t.minute;out.tm_sec=t.second;return out;
#endif
}
int recording_start(Recording *r,Audio *a,char *error,size_t cap){
 if(r->on)return 1;
#ifdef __vita__
 mkdir("ux0:/data",0777);mkdir("ux0:/data/vitadj",0777);
#endif
 mkdir(RECORD_DIR,0777);int mb=free_space();
 if(mb>=0&&mb<KEEP_FREE_MB*2){snprintf(error,cap,"Memoria piena: libera spazio per registrare");return 0;}
 struct tm tm=local_now();char day[64],when[40];
 strftime(day,sizeof(day),RECORD_DIR "/mix-%Y%m%d-%H%M%S",&tm);strftime(when,sizeof(when),"%d/%m/%Y %H:%M",&tm);
 r->lame=lame_open();r->mp3=r->lame!=NULL;r->file=NULL;r->tracks=0;r->audio=a;
 for(int i=0;i<100&&!r->file;i++){if(i)snprintf(r->base,sizeof(r->base),"%s-%02d",day,i);else snprintf(r->base,sizeof(r->base),"%s",day);r->part=1;open_part(r);}
 SDL_AtomicSet(&r->stop,0);SDL_AtomicSet(&r->failed,RECORD_OK);SDL_AtomicSet(&r->free_mb,mb);
 audio_lock(a);a->record_read=a->record_write=0;a->record_lost=0;a->record_total=0;audio_unlock(a);
 r->thread=r->file?SDL_CreateThreadWithStackSize(recorder,"registra",256*1024,r):NULL;
 if(!r->thread){
  if(r->file){fclose(r->file);r->file=NULL;remove(r->path);}
  if(r->lame)lame.close(r->lame);
  r->lame=NULL;snprintf(error,cap,"Impossibile creare la registrazione");return 0;}
 snprintf(r->list,sizeof(r->list),"%s.txt",r->base);FILE *f=fopen(r->list,"w");if(f){fprintf(f,tr("Vita DJ - Serata del %s"),when);fputs("\n\n",f);fclose(f);}
 audio_lock(a);a->recording=1;audio_unlock(a);r->on=1;return 1;
}
int recording_state(Recording *r){return SDL_AtomicGet(&r->failed);}
int recording_stop(Recording *r,Audio *a){
 if(!r->on)return 1;
 int ok=0;audio_lock(a);a->recording=0;audio_unlock(a);SDL_AtomicSet(&r->stop,1);SDL_WaitThread(r->thread,&ok);r->thread=NULL;
 if(r->lame)lame.close(r->lame);
 r->lame=NULL;r->on=0;return ok;
}
double recording_seconds(Audio *a){audio_lock(a);unsigned long long n=a->record_total;audio_unlock(a);return (double)n/DJ_RATE;}
int recording_minutes_left(Recording *r){int mb=SDL_AtomicGet(&r->free_mb);if(mb<0)return -1;mb-=KEEP_FREE_MB;return mb<=0?0:(int)(mb*1048576./(r->mp3?MP3_KBPS*125:DJ_RATE*4)/60);}
void recording_note(Recording *r,double seconds,const char *title){
 if(!r->on)return;
 int t=(int)seconds;FILE *f=fopen(r->list,"a");if(!f)return;
 fprintf(f,"%02d:%02d:%02d  %s\n",t/3600,t/60%60,t%60,title);fclose(f);r->tracks++;
}
