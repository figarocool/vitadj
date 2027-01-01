#include "record.h"
#include <sys/stat.h>
#include <time.h>
#include <string.h>
/* Sulle console la cartella del programma e' in sola lettura: si salva fra i dati. */
#ifdef __vita__
#define RECORD_DIR "ux0:/data/vitadj/recordings"
#elif defined(__PSP__)
#define RECORD_DIR "ms0:/PSP/GAME/VitaDJ/recordings"
#else
#define RECORD_DIR "recordings"
#endif
static void word(FILE *f,uint32_t x,int n){for(int i=0;i<n;i++)fputc((int)((x>>(i*8))&255),f);}
static void header(FILE *f,uint32_t n){fseek(f,0,SEEK_SET);fwrite("RIFF",1,4,f);word(f,36+n,4);fwrite("WAVEfmt ",1,8,f);word(f,16,4);word(f,1,2);word(f,2,2);word(f,DJ_RATE,4);word(f,DJ_RATE*4,4);word(f,4,2);word(f,16,2);fwrite("data",1,4,f);word(f,n,4);}
int recording_start(Recording *r,Audio *a,char *error,size_t cap){
 if(r->file)return 1;

#ifdef __vita__
 mkdir("ux0:/data",0777);mkdir("ux0:/data/vitadj",0777);
#endif
 mkdir(RECORD_DIR,0777);time_t now=time(NULL);struct tm *tm=localtime(&now);
 char base[192];strftime(base,sizeof(base),RECORD_DIR "/mix-%Y%m%d-%H%M%S",tm);
 for(int i=0;i<100;i++){snprintf(r->path,sizeof(r->path),"%s-%02d.wav",base,i);r->file=fopen(r->path,"wbx");if(r->file)break;}
 if(!r->file){snprintf(error,cap,"Impossibile creare la registrazione");return 0;}r->bytes=0;r->failed=0;header(r->file,0);
 audio_lock(a);a->record_read=a->record_write=0;a->record_overflow=0;a->recording=1;audio_unlock(a);return 1;
}
int recording_flush(Recording *r,Audio *a){
 if(!r->file)return 1;
 int16_t copy[8192];
 for(;;){size_t n=0;audio_lock(a);while(a->record_read!=a->record_write&&n<4096){copy[n*2]=a->record[a->record_read*2];copy[n*2+1]=a->record[a->record_read*2+1];a->record_read=(a->record_read+1)%DJ_RECORD_RING;n++;}audio_unlock(a);
 if(!n)break;
 if(r->bytes>UINT32_MAX-44-n*4||fwrite(copy,4,n,r->file)!=n){r->failed=1;return 0;}r->bytes+=(uint32_t)(n*4);
 }return 1;
}
int recording_stop(Recording *r,Audio *a){if(!r->file)return 1;audio_lock(a);a->recording=0;audio_unlock(a);recording_flush(r,a);header(r->file,r->bytes);int ok=!r->failed&&!ferror(r->file);if(fclose(r->file))ok=0;r->file=NULL;return ok;}
