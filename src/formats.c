#include "formats.h"
#include <FLAC/stream_decoder.h>
#include <math.h>
#include <ogg/ogg.h>
#include <opus/opus.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vorbis/vorbisfile.h>

enum {NONE,PCM,FLACS,VORBIS,OPUS};
struct Source {
 int kind,rate,channels;long long length;
 /* WAV e AIFF */
 FILE *file;int bytes,floating,big,unsigned8;long long left;
 /* FLAC: un blocco decodificato alla volta */
 FLAC__StreamDecoder *flac;float *block;size_t block_cap,block_n,block_at;unsigned char *cover;size_t cover_size;int failed;
 OggVorbis_File vorbis;int vorbis_open;
 /* OPUS */
 ogg_sync_state sync;ogg_stream_state stream;int ogg_open,stream_open,skip;OpusDecoder *opus;long long given;
};
static uint32_t le(const unsigned char *p,int n){uint32_t v=0;for(int i=n-1;i>=0;i--)v=v<<8|p[i];return v;}
static uint32_t be(const unsigned char *p,int n){uint32_t v=0;for(int i=0;i<n;i++)v=v<<8|p[i];return v;}
static int kind_of(const char *path){
 unsigned char h[64]={0};FILE *f=fopen(path,"rb");if(!f)return NONE;size_t n=fread(h,1,sizeof(h),f);fclose(f);if(n<12)return NONE;
 if((!memcmp(h,"RIFF",4)&&!memcmp(h+8,"WAVE",4))||(!memcmp(h,"FORM",4)&&!memcmp(h+8,"AIF",3)))return PCM;
 if(!memcmp(h,"fLaC",4))return FLACS;
 if(!memcmp(h,"OggS",4)){for(size_t i=0;i+8<=n;i++)if(!memcmp(h+i,"OpusHead",8))return OPUS;return VORBIS;}
 return NONE;
}
int source_recognised(const char *path){return kind_of(path)!=NONE;}

/* ---- WAV e AIFF ---- */
static int pcm_open(Source *s,const char *path){
 unsigned char h[40];long long data=-1,size=0;s->file=fopen(path,"rb");if(!s->file||fread(h,1,12,s->file)!=12)return 0;
 int aiff=!memcmp(h,"FORM",4),bits=0;s->big=aiff;
 while(fread(h,1,8,s->file)==8){
  uint32_t n=aiff?be(h+4,4):le(h+4,4);long at=ftell(s->file);
  if(!aiff&&!memcmp(h,"fmt ",4)){if(n<16||fread(h,1,n<40?16:40,s->file)<16)return 0;int tag=(int)le(h,2);if(tag==0xfffe&&n>=40)tag=(int)le(h+24,2);if(tag!=1&&tag!=3)return 0;s->floating=tag==3;s->channels=(int)le(h+2,2);s->rate=(int)le(h+4,4);bits=(int)le(h+14,2);}
  else if(aiff&&!memcmp(h,"COMM",4)){if(n<18||fread(h,1,n<22?18:22,s->file)<18)return 0;s->channels=(int)be(h,2);bits=(int)be(h+6,2);s->rate=(int)ldexp((double)be(h+10,4),(int)(be(h+8,2)&0x7fff)-16383-31);
   if(n>=22){if(!memcmp(h+18,"sowt",4))s->big=0;else if(!memcmp(h+18,"fl32",4)||!memcmp(h+18,"FL32",4))s->floating=1;else if(memcmp(h+18,"NONE",4))return 0;}}
  else if(!memcmp(h,aiff?"SSND":"data",4)){data=at;size=n;if(aiff){if(fread(h,1,8,s->file)!=8)return 0;data+=8+be(h,4);size-=8+(long long)be(h,4);}if(bits)break;}
  if(fseek(s->file,at+(long)n+(long)(n&1),SEEK_SET))break;
 }
 s->bytes=(bits+7)/8;s->unsigned8=!aiff&&s->bytes==1;
 if(data<0||size<=0||s->channels<1||s->channels>8||s->bytes<1||s->bytes>8||(s->floating?s->bytes!=4&&s->bytes!=8:s->bytes>4))return 0;
 /* Un file tagliato, o una registrazione mai chiusa, puo' dichiarare piu' di quello che c'e'. */
 if(fseek(s->file,0,SEEK_END))return 0;
 long long end=ftell(s->file);if(data+size>end)size=end-data;if(size<=0||fseek(s->file,(long)data,SEEK_SET))return 0;
 s->left=s->length=size/(s->channels*s->bytes);return s->length>0;
}
static float pcm_value(const Source *s,const unsigned char *p){
 if(s->floating){unsigned char b[8];for(int i=0;i<s->bytes;i++)b[i]=s->big?p[s->bytes-1-i]:p[i];float x;if(s->bytes==4)memcpy(&x,b,4);else{double d;memcpy(&d,b,8);x=(float)d;}return isfinite(x)?x:0;}
 if(s->unsigned8)return (p[0]-128)/128.f;
 uint32_t v=s->big?be(p,s->bytes):le(p,s->bytes);return (float)(int32_t)(v<<(32-8*s->bytes))/2147483648.f;
}
static long pcm_read(Source *s,float *out,size_t frames){
 unsigned char raw[6144];size_t each=(size_t)(s->channels*s->bytes),n=sizeof(raw)/each;if(n>frames)n=frames;if((long long)n>s->left)n=(size_t)s->left;if(!n)return 0;
 n=fread(raw,each,n,s->file);s->left=n?s->left-(long long)n:0;
 for(size_t i=0;i<n;i++){const unsigned char *p=raw+i*each;out[i*2]=pcm_value(s,p);out[i*2+1]=s->channels>1?pcm_value(s,p+s->bytes):out[i*2];}
 return (long)n;
}

/* ---- FLAC ---- */
static FLAC__StreamDecoderWriteStatus flac_write(const FLAC__StreamDecoder *d,const FLAC__Frame *frame,const FLAC__int32 *const buffer[],void *data){
 (void)d;Source *s=data;size_t n=frame->header.blocksize;int ch=(int)frame->header.channels;float k=1.f/(float)(1u<<(frame->header.bits_per_sample-1));
 if(n>s->block_cap){float *p=realloc(s->block,n*2*sizeof(float));if(!p){s->failed=1;return FLAC__STREAM_DECODER_WRITE_STATUS_ABORT;}s->block=p;s->block_cap=n;}
 for(size_t i=0;i<n;i++){s->block[i*2]=buffer[0][i]*k;s->block[i*2+1]=buffer[ch>1?1:0][i]*k;}
 s->block_n=n;s->block_at=0;return FLAC__STREAM_DECODER_WRITE_STATUS_CONTINUE;
}
static void flac_meta(const FLAC__StreamDecoder *d,const FLAC__StreamMetadata *m,void *data){
 (void)d;Source *s=data;
 if(m->type==FLAC__METADATA_TYPE_STREAMINFO){s->rate=(int)m->data.stream_info.sample_rate;s->channels=(int)m->data.stream_info.channels;s->length=(long long)m->data.stream_info.total_samples;}
 else if(m->type==FLAC__METADATA_TYPE_PICTURE&&!s->cover&&m->data.picture.data_length){s->cover=malloc(m->data.picture.data_length);if(s->cover){s->cover_size=m->data.picture.data_length;memcpy(s->cover,m->data.picture.data,s->cover_size);}}
}
/* Un blocco rovinato si salta: il decoder riprende da quello dopo. */
static void flac_error(const FLAC__StreamDecoder *d,FLAC__StreamDecoderErrorStatus e,void *data){(void)d;(void)e;(void)data;}
static int flac_open(Source *s,const char *path){
 s->flac=FLAC__stream_decoder_new();if(!s->flac)return 0;FLAC__stream_decoder_set_metadata_respond(s->flac,FLAC__METADATA_TYPE_PICTURE);
 return FLAC__stream_decoder_init_file(s->flac,path,flac_write,flac_meta,flac_error,s)==FLAC__STREAM_DECODER_INIT_STATUS_OK&&FLAC__stream_decoder_process_until_end_of_metadata(s->flac)&&s->rate>0;
}
static long flac_read(Source *s,float *out,size_t frames){
 while(s->block_at>=s->block_n){s->block_n=s->block_at=0;if(FLAC__stream_decoder_get_state(s->flac)==FLAC__STREAM_DECODER_END_OF_STREAM)return 0;if(!FLAC__stream_decoder_process_single(s->flac)||s->failed)return -1;}
 size_t n=s->block_n-s->block_at;if(n>frames)n=frames;memcpy(out,s->block+s->block_at*2,n*2*sizeof(float));s->block_at+=n;return (long)n;
}

/* ---- OGG Vorbis ---- */
static int vorbis_start(Source *s,const char *path){
 if(ov_fopen(path,&s->vorbis))return 0;
 s->vorbis_open=1;vorbis_info *i=ov_info(&s->vorbis,-1);if(!i)return 0;s->rate=(int)i->rate;s->channels=i->channels;ogg_int64_t n=ov_pcm_total(&s->vorbis,-1);s->length=n>0?n:0;return s->rate>0;
}
static long vorbis_take(Source *s,float *out,size_t frames){
 float **pcm;int section;long n;do n=ov_read_float(&s->vorbis,&pcm,(int)(frames<4096?frames:4096),&section);while(n==OV_HOLE);
 if(n<=0)return n?-1:0;
 vorbis_info *i=ov_info(&s->vorbis,-1);if(!i||i->rate!=s->rate)return -1;
 for(long k=0;k<n;k++){out[k*2]=pcm[0][k];out[k*2+1]=pcm[i->channels>1?1:0][k];}return n;
}

/* ---- OPUS dentro OGG ---- */
static int opus_packet(Source *s,ogg_packet *p){
 for(;;){
  if(s->stream_open){int r=ogg_stream_packetout(&s->stream,p);if(r==1)return 1;if(r<0)continue;}
  ogg_page page;int r;while((r=ogg_sync_pageout(&s->sync,&page))!=1){if(r<0)continue;char *b=ogg_sync_buffer(&s->sync,8192);size_t n=b?fread(b,1,8192,s->file):0;if(!n)return 0;ogg_sync_wrote(&s->sync,(long)n);}
  if(!s->stream_open){if(ogg_stream_init(&s->stream,ogg_page_serialno(&page)))return 0;s->stream_open=1;}
  ogg_stream_pagein(&s->stream,&page);
 }
}
static int opus_start(Source *s,const char *path){
 s->file=fopen(path,"rb");if(!s->file)return 0;
 /* La durata sta nell'ultima pagina. */
 static const long tail=65536;unsigned char *b=malloc((size_t)tail);long long last=0;if(b&&!fseek(s->file,0,SEEK_END)){long end=ftell(s->file),from=end>tail?end-tail:0;fseek(s->file,from,SEEK_SET);size_t n=fread(b,1,(size_t)(end-from),s->file);for(size_t i=n;i-->0;)if(i+14<=n&&!memcmp(b+i,"OggS",4)){last=(long long)le(b+i+6,4)|(long long)le(b+i+10,4)<<32;break;}}free(b);rewind(s->file);
 ogg_sync_init(&s->sync);s->ogg_open=1;ogg_packet p;
 if(!opus_packet(s,&p)||p.bytes<19||memcmp(p.packet,"OpusHead",8))return 0;
 s->channels=p.packet[9];s->skip=(int)le(p.packet+10,2);if(p.packet[18]!=0||s->channels<1||s->channels>2)return 0;
 if(!opus_packet(s,&p))return 0; /* i titoli */
 int error;s->opus=opus_decoder_create(48000,2,&error);s->rate=48000;s->length=last>s->skip?last-s->skip:0;return s->opus&&!error;
}
static long opus_take(Source *s,float *out,size_t frames){
 if(!s->block){s->block=malloc(5760*2*sizeof(float));if(!s->block)return -1;}
 while(s->block_at>=s->block_n){ogg_packet p;if(!opus_packet(s,&p))return 0;int n=opus_decode_float(s->opus,p.packet,(opus_int32)p.bytes,s->block,5760,0);if(n<=0)continue;s->block_n=(size_t)n;s->block_at=(size_t)(s->skip<n?s->skip:n);s->skip-=(int)s->block_at;}
 size_t n=s->block_n-s->block_at;if(n>frames)n=frames;if(s->length&&s->given+(long long)n>s->length)n=(size_t)(s->length-s->given);
 memcpy(out,s->block+s->block_at*2,n*2*sizeof(float));s->block_at+=n;s->given+=(long long)n;return (long)n;
}

Source *source_open(const char *path,char *error,size_t cap){
 Source *s=calloc(1,sizeof(*s));if(!s){snprintf(error,cap,"Memoria insufficiente");return NULL;}
 s->kind=kind_of(path);int ok=s->kind==PCM?pcm_open(s,path):s->kind==FLACS?flac_open(s,path):s->kind==VORBIS?vorbis_start(s,path):s->kind==OPUS?opus_start(s,path):0;
 if(!ok||s->rate<4000||s->rate>384000){snprintf(error,cap,"File audio rovinato o di un tipo non supportato");source_close(s);return NULL;}
 return s;
}
int source_rate(const Source *s){return s->rate;}
long long source_length(const Source *s){return s->length;}
long source_read(Source *s,float *out,size_t frames){return s->kind==PCM?pcm_read(s,out,frames):s->kind==FLACS?flac_read(s,out,frames):s->kind==VORBIS?vorbis_take(s,out,frames):opus_take(s,out,frames);}
const unsigned char *source_cover(const Source *s,size_t *size){*size=s->cover_size;return s->cover;}
void source_close(Source *s){
 if(!s)return;
 if(s->flac)FLAC__stream_decoder_delete(s->flac);
 if(s->vorbis_open)ov_clear(&s->vorbis);
 if(s->opus)opus_decoder_destroy(s->opus);
 if(s->stream_open)ogg_stream_clear(&s->stream);
 if(s->ogg_open)ogg_sync_clear(&s->sync);
 if(s->file)fclose(s->file);
 free(s->block);free(s->cover);free(s);
}
