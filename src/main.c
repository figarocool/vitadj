#include <SDL.h>
#include <SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <setjmp.h>
#include <png.h>
#include <jpeglib.h>
#include "lang.h"
#define T(s) tr(s)
#include "audio.h"
#include "update.h"
#include "desktop.h"
#include "record.h"
#include "tonearm.h"
#include "platter.h"
#define W 1024
#define H 769
#define MAX_TRACKS 256
#define MAX_BROWSER_ENTRIES 256
#if defined(__vita__) || defined(__PSP__)
#define HANDHELD_UI 1
#else
#define HANDHELD_UI 0
#endif
#ifdef __PSP__
#define HANDHELD_PSP 1
#else
#define HANDHELD_PSP 0
#endif
/* La PSP disegna a meta' misura: le lettere si preparano gia' piccole, cosi' restano nitide. */
#define TEXT_SCALE (KEYS_ONLY?2:1)
/* Comandi senza touch: PSP vera o sua anteprima su PC. */
#define KEYS_ONLY (HANDHELD_PSP || handheld_preview==2)
#define HANDHELD_ACTIVE (HANDHELD_UI || handheld_preview)
#define TAU 6.283185307f
#ifdef __PSP__
#include <psppower.h>
#include <pspthreadman.h>
#endif
#ifdef __vita__
#include <psp2/ctrl.h>
#include <psp2/power.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
/* Tre brani da 88 MB (TRACK_LIMIT in audio.c) piu' il resto; serve ATTRIBUTE2=12 nel pacchetto. */
unsigned int _newlib_heap_size_user=276*1024*1024;
#endif
typedef struct {SDL_Thread *thread;SDL_atomic_t done,progress;Track *result;char path[1024],error[256];int autoplay;} LoadJob;
typedef struct {LoadJob *job;Track *next;const Track *cover_owner;SDL_Texture *cover_texture;float time,angle,arm_deploy;int changing,autoplay;float loop_beats;double next_cue,next_hot[8];float parked;} DeckUI;
typedef struct {Track *track;double position,cue,hot[8],loop_start,loop_end;int playing,loop,pad_mode,fx,scratching,fx_enabled,effects[8];float pitch,gain,volume,eq[3],wet,filter,peak,feedback,delay_seconds,sweep;int delay_on,kill,keylock,echo;} View;
static SDL_Renderer *renderer;static SDL_Window *window;static TTF_Font *font,*small;static SDL_Texture *platter_base_texture;
/* Sulla PSP SDL sceglierebbe da solo un formato con un bit di trasparenza: lettere e dischi perdono i bordi. */
static SDL_Texture *surface_texture(SDL_Renderer *to,SDL_Surface *from){
#ifdef __PSP__
 SDL_Surface *full=SDL_ConvertSurfaceFormat(from,SDL_PIXELFORMAT_ABGR8888,0);if(!full)return NULL;
 SDL_Texture *t=SDL_CreateTexture(to,SDL_PIXELFORMAT_ABGR8888,SDL_TEXTUREACCESS_STATIC,full->w,full->h);
 if(t){SDL_UpdateTexture(t,NULL,full->pixels,full->pitch);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);}
 SDL_FreeSurface(full);return t;
#else
 return SDL_CreateTextureFromSurface(to,from);
#endif
}
static Audio audio;static Recording recording;static DeckUI decks[2];static View view[2];
static char tracks[MAX_TRACKS][1024];static int track_count,selection=-1,active,browsing,running=1;
/* help: 0 chiuso, 1 comandi, 2 About */
static int picker_deck=-1,help,config,panel_mode,drag=-1,automix,auto_target=-1,smoke;
static int handheld_preview;
typedef struct {char name[256],path[1024];int directory;} BrowserEntry;
static BrowserEntry browser_entries[MAX_BROWSER_ENTRIES];
static int browser_count,browser_selection,browser_root=1;static char music_dir[1024];
static char browser_path[1024];
static char browser_saved_path[2][1024];
static int browser_saved_root[2]={1,1};
static int expanded=1;
static float auto_elapsed,auto_from,status_time,mix_cross,mix_master,mix_peak,auto_duration=8.f;static int auto_used[2],automix_loading[2],auto_fade_active,auto_to,auto_failures,auto_return=-1;static float auto_pitch;static char status[256];
static float tap_period[2];static Uint32 last_tap[2];
static int control_modifier,select_held,select_used;
static void automix_stop(void){automix=0;auto_target=-1;auto_fade_active=0;automix_loading[0]=automix_loading[1]=0;}
static void queue_fallback(void);static void queue_start(void);static void message(const char *s);
static void automix_toggle(void){
 if(automix){if(auto_fade_active){int chosen=audio.cross>=.5f?1:0;audio_lock(&audio);audio.cross=(float)chosen;audio.deck[1-chosen].playing=0;audio_unlock(&audio);active=chosen;}automix_stop();}
 else{queue_fallback();message(track_count?"Automix attivo":"La coda e' vuota");automix=1;auto_target=-1;auto_fade_active=0;auto_used[0]=auto_used[1]=0;queue_start();}
}
static float handheld_scale_x=1.f,handheld_scale_y=1.f;
/* ---- Vista console 960x544: il mixer centrale resta fermo, cambiano solo i due deck ---- */
enum {V_BOTTOM=436,V_EQ_Y=252,V_EQ_H=86,V_CROSS_Y=391,V_CROSS_X0=370,V_CROSS_X1=590,V_BAR_X=414,V_BAR_W=150};
static const int v_fader_x[5]={360,420,480,540,600};
static SDL_Rect v_center(int y,int h){return (SDL_Rect){340,y,280,h};}
static SDL_Rect v_deck(int i,int y,int h){return (SDL_Rect){i?640:14,y,306,h};}
static SDL_Rect v_title(int i){return (SDL_Rect){i?636:10,39,314,29};}
static SDL_Rect v_live(int row){return v_center(139+row*32,29);}
static SDL_Rect v_transport(int i){return expanded?v_deck(i,270,38):v_deck(i,374,56);}
static SDL_Rect v_wave(int i){return expanded?v_deck(i,249,17):v_deck(i,346,22);}
static SDL_Rect v_modes(int i){return v_deck(i,313,25);}
static SDL_Rect v_pads(int i,int row){return v_deck(i,342+row*47,43);}
static int v_pitch_x(int i){return i?930:30;}
static int v_pitch_y(void){return 88;}
static int v_pitch_h(void){return expanded?106:200;}
static SDL_Rect v_percent(int i){return (SDL_Rect){v_pitch_x(i)-20,v_pitch_y()+v_pitch_h()+10,46-6,20};}
static SDL_Rect v_bottom(int k){return (SDL_Rect){k==0?12:k==1?330:640,442,k==1?300:308,42};}
static void vita_layout(int i,float *cx,float *cy,float *diameter){*cx=i?786.f:174.f;*cy=expanded?148.f:195.f;*diameter=expanded?136.f:216.f;}
static void click_vita(int x,int y,int shifted);
static void drag_control_vita(int kind,int x,int y);
typedef struct {int source;SDL_FingerID finger;SDL_TouchID touch;PlatterDragScaled platter;} ScratchGesture;
static ScratchGesture gestures[2];static SDL_FingerID control_finger;static SDL_TouchID control_touch;static int touch_control;
static Sint16 stick_axes[2][2];static int stick_scratching[2];
static const char *fx_names[8]={"DELAY","LOW PASS","HIGH PASS","DRIVE","CRUSH","TREMOLO","FLANGER","REVERB"};
static const char *asset_root="assets";
static SDL_Color white={194,213,209,255},green={100,240,169,255};
static void platter_layout(int i,float *cx,float *cy,float *diameter){*cx=124.f+661.f*i;*cy=234.f;*diameter=194.f;}
static void load(int i,const char *path);
static const SDL_Rect ABOUT_PC={760,120,150,32},ABOUT_VITA={366,57,116,32};
static void queue_add(const char *path);static void full_path(const char *in,char *out,size_t cap);
static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
static void message(const char *s){snprintf(status,sizeof(status),"%s",tr(s));status_time=6;}
static SDL_Texture *texture(const char *name,int key){char p[512];snprintf(p,sizeof(p),"%s/%s",asset_root,name);SDL_Surface *s=SDL_LoadBMP(p);if(!s){fprintf(stderr,"%s\n",SDL_GetError());return NULL;}if(key)SDL_SetColorKey(s,SDL_TRUE,SDL_MapRGB(s->format,255,0,255));SDL_Texture *t=surface_texture(renderer,s);SDL_FreeSurface(s);return t;}
static SDL_Texture *make_platter_base(void){
 const int side=320,center=159;SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormat(0,side,side,32,SDL_PIXELFORMAT_ARGB8888);if(!surface)return NULL;
 if(SDL_MUSTLOCK(surface))SDL_LockSurface(surface);
 for(int y=0;y<side;y++)for(int x=0;x<side;x++){float dx=x-center,dy=y-center,r=sqrtf(dx*dx+dy*dy);Uint8 red=0,green_c=0,blue=0,alpha=0;
  if(r<146){int shade=(int)(26-r*.025f)+((x*7+y*11)%3);red=(Uint8)shade;green_c=(Uint8)(shade+3);blue=(Uint8)(shade+2);alpha=255;}
  else if(r<149){red=13;green_c=18;blue=17;alpha=255;}
  else if(r<155){float light=96+16*sinf(atan2f(dy,dx)+1.1f)+(r>152?13:0);red=(Uint8)clamp(light*.91f,0,255);green_c=(Uint8)clamp(light,0,255);blue=(Uint8)clamp(light*.82f,0,255);alpha=255;}
  else if(r<159){red=20;green_c=27;blue=25;alpha=(Uint8)clamp((159-r)*64,0,255);}
  Uint32 pixel=SDL_MapRGBA(surface->format,red,green_c,blue,alpha);memcpy((Uint8*)surface->pixels+y*surface->pitch+x*4,&pixel,4);
 }
 if(SDL_MUSTLOCK(surface))SDL_UnlockSurface(surface);
 SDL_Texture *result=surface_texture(renderer,surface);SDL_FreeSurface(surface);if(result)SDL_SetTextureBlendMode(result,SDL_BLENDMODE_BLEND);return result;
}
static void draw_platter_base(int i){float cx,cy,size;platter_layout(i,&cx,&cy,&size);float sx=HANDHELD_ACTIVE?handheld_scale_x:1,sy=HANDHELD_ACTIVE?handheld_scale_y:1;int diameter=(int)lrintf(size*sx+18);SDL_Rect dst={(int)lrintf(cx*sx)-diameter/2,(int)lrintf(cy*sy)-diameter/2,diameter,diameter};float old_x,old_y;SDL_RenderGetScale(renderer,&old_x,&old_y);if(HANDHELD_ACTIVE)SDL_RenderSetScale(renderer,1,1);SDL_RenderCopy(renderer,platter_base_texture,NULL,&dst);if(HANDHELD_ACTIVE)SDL_RenderSetScale(renderer,old_x,old_y);}
static void color(int r,int g,int b,int a){SDL_SetRenderDrawColor(renderer,r,g,b,a);}
typedef struct {struct jpeg_error_mgr base;jmp_buf jump;} JpegFailure;
static void jpeg_failure(j_common_ptr c){JpegFailure *e=(JpegFailure*)c->err;longjmp(e->jump,1);}
static SDL_Surface *cover_surface(const Track *track){
 if(!track||!track->cover||!track->cover_size)return NULL;
 const unsigned char *data=track->cover;size_t bytes=track->cover_size;SDL_Surface *source=NULL;
 if(bytes>=8&&!memcmp(data,"\x89PNG\r\n\x1a\n",8)){png_image image;memset(&image,0,sizeof(image));image.version=PNG_IMAGE_VERSION;if(!png_image_begin_read_from_memory(&image,data,bytes))return NULL;if(image.width>4096||image.height>4096){png_image_free(&image);return NULL;}image.format=PNG_FORMAT_RGBA;source=SDL_CreateRGBSurfaceWithFormat(0,(int)image.width,(int)image.height,32,SDL_PIXELFORMAT_RGBA32);if(!source||!png_image_finish_read(&image,NULL,source->pixels,source->pitch,NULL)){if(source)SDL_FreeSurface(source);source=NULL;}png_image_free(&image);
 }else if(bytes>=3&&data[0]==0xff&&data[1]==0xd8&&data[2]==0xff){struct jpeg_decompress_struct cinfo;memset(&cinfo,0,sizeof(cinfo));JpegFailure failure;cinfo.err=jpeg_std_error(&failure.base);failure.base.error_exit=jpeg_failure;if(setjmp(failure.jump)){jpeg_destroy_decompress(&cinfo);return NULL;}jpeg_create_decompress(&cinfo);jpeg_mem_src(&cinfo,(unsigned char*)data,(unsigned long)bytes);if(jpeg_read_header(&cinfo,TRUE)!=JPEG_HEADER_OK){jpeg_destroy_decompress(&cinfo);return NULL;}cinfo.out_color_space=JCS_RGB;jpeg_start_decompress(&cinfo);if(cinfo.output_width>4096||cinfo.output_height>4096){jpeg_destroy_decompress(&cinfo);return NULL;}source=SDL_CreateRGBSurfaceWithFormat(0,(int)cinfo.output_width,(int)cinfo.output_height,24,SDL_PIXELFORMAT_RGB24);if(source){if(SDL_MUSTLOCK(source))SDL_LockSurface(source);while(cinfo.output_scanline<cinfo.output_height){JSAMPROW row=(JSAMPROW)((Uint8*)source->pixels+cinfo.output_scanline*source->pitch);jpeg_read_scanlines(&cinfo,&row,1);}if(SDL_MUSTLOCK(source))SDL_UnlockSurface(source);}jpeg_finish_decompress(&cinfo);jpeg_destroy_decompress(&cinfo);
 }else if(bytes>=2&&data[0]=='B'&&data[1]=='M'){SDL_RWops *rw=SDL_RWFromConstMem(data,(int)bytes);if(rw)source=SDL_LoadBMP_RW(rw,1);}
 return source;
}
static SDL_Texture *make_cover_texture(const Track *track){
 SDL_Surface *source=cover_surface(track);if(!source)return NULL;const int side=128;SDL_Surface *round=SDL_CreateRGBSurfaceWithFormat(0,side,side,32,SDL_PIXELFORMAT_RGBA32);if(!round){SDL_FreeSurface(source);return NULL;}SDL_Rect src={0,0,source->w,source->h};if(src.w>src.h){src.x=(src.w-src.h)/2;src.w=src.h;}else if(src.h>src.w){src.y=(src.h-src.w)/2;src.h=src.w;}SDL_Rect dst={0,0,side,side};if(SDL_BlitScaled(source,&src,round,&dst)){SDL_FreeSurface(source);SDL_FreeSurface(round);return NULL;}SDL_FreeSurface(source);
 if(SDL_MUSTLOCK(round))SDL_LockSurface(round);
 for(int y=0;y<side;y++)for(int x=0;x<side;x++){Uint32 *p=(Uint32*)((Uint8*)round->pixels+y*round->pitch)+x;Uint8 r,g,b,a;SDL_GetRGBA(*p,round->format,&r,&g,&b,&a);float d=sqrtf((x-63.5f)*(x-63.5f)+(y-63.5f)*(y-63.5f));float mask=clamp(64.0f-d,0,1);*p=SDL_MapRGBA(round->format,r,g,b,(Uint8)(a*mask));}
 if(SDL_MUSTLOCK(round))SDL_UnlockSurface(round);
 SDL_Texture *texture=surface_texture(renderer,round);SDL_FreeSurface(round);if(texture)SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);return texture;
}
static void ensure_cover(int i){DeckUI *u=&decks[i];const Track *track=view[i].track;if(u->cover_owner==track)return;if(u->cover_texture)SDL_DestroyTexture(u->cover_texture);u->cover_texture=NULL;u->cover_owner=track;if(track&&track->cover)u->cover_texture=make_cover_texture(track);}
static void draw_record_center(int i,float cx,float cy,float diameter,float angle){ensure_cover(i);if(decks[i].cover_texture){int size=(int)lrintf(diameter*.36f);SDL_Rect label={(int)lrintf(cx)-size/2,(int)lrintf(cy)-size/2,size,size};SDL_RenderCopyEx(renderer,decks[i].cover_texture,NULL,&label,angle,NULL,SDL_FLIP_NONE);}int r=(int)lrintf(diameter*.038f);if(r<3)r=3;if(r>8)r=8;for(int y=-r;y<=r;y++){int w=(int)sqrtf((float)(r*r-y*y));int shade=118+(r-abs(y))*9;color(32,38,38,255);SDL_RenderDrawLine(renderer,(int)cx-w-1,(int)cy+y+1,(int)cx+w+1,(int)cy+y+1);color(shade,shade+5,shade+7,255);SDL_RenderDrawLine(renderer,(int)cx-w,(int)cy+y,(int)cx+w,(int)cy+y);}color(222,231,228,255);SDL_RenderDrawLine(renderer,(int)cx-r/2,(int)cy-r/2,(int)cx+r/3,(int)cy-r/2);color(80,90,91,255);SDL_RenderDrawPoint(renderer,(int)cx+r/3,(int)cy+r/3);}
static void fill(int x,int y,int w,int h,int r,int g,int b){color(r,g,b,255);SDL_Rect box={x,y,w,h};SDL_RenderFillRect(renderer,&box);}
/* Le scritte gia' disegnate si tengono da parte: rifarle a ogni immagine costa troppo sulla Vita. */
#ifdef __PSP__
enum {WRITTEN=64};
#else
enum {WRITTEN=224};
#endif
static struct {char s[120];Uint32 colour;int tiny,w,h;SDL_Texture *t;unsigned used;} written[WRITTEN];static unsigned write_clock;
static SDL_Texture *glyphs(const char *s,SDL_Color c,int tiny,int *w,int *h){
 Uint32 colour=(Uint32)c.r<<16|(Uint32)c.g<<8|c.b;int old=0;char shorter[120];if(!*s)return NULL;
 if(strlen(s)>=sizeof(shorter)){size_t n=sizeof(shorter)-1;while(n&&((unsigned char)s[n]&0xc0)==0x80)n--;memcpy(shorter,s,n);shorter[n]=0;s=shorter;}
 for(int i=0;i<WRITTEN;i++){if(written[i].t&&written[i].colour==colour&&written[i].tiny==tiny&&!strcmp(written[i].s,s)){written[i].used=++write_clock;*w=written[i].w;*h=written[i].h;return written[i].t;}if(written[i].used<written[old].used)old=i;}
 SDL_Surface *p=TTF_RenderUTF8_Blended(tiny?small:font,s,c);if(!p)return NULL;
#ifdef __PSP__
 if(p->w>512)p->w=512;/* la PSP non disegna immagini piu' larghe: un titolo lungo restava invisibile */
#endif
 SDL_Texture *t=surface_texture(renderer,p);*w=p->w*TEXT_SCALE;*h=p->h*TEXT_SCALE;SDL_FreeSurface(p);if(!t)return NULL;
 if(written[old].t)SDL_DestroyTexture(written[old].t);
 snprintf(written[old].s,sizeof(written[old].s),"%s",s);written[old].colour=colour;written[old].tiny=tiny;written[old].w=*w;written[old].h=*h;written[old].t=t;written[old].used=++write_clock;return t;
}
/* Sulla PSP un punto dello schermo ne vale due del disegno: su un numero dispari le lettere si rovinano. */
static SDL_Rect crisp(SDL_Rect r){if(TEXT_SCALE==2){r.x&=~1;r.y&=~1;r.w&=~1;r.h&=~1;}return r;}
static void text(const char *s,int x,int y,SDL_Color c,int tiny){int w,h;SDL_Texture *t=glyphs(s,c,tiny,&w,&h);if(!t)return;SDL_Rect b=crisp((SDL_Rect){x,y,w,h});SDL_RenderCopy(renderer,t,NULL,&b);}
static void clipped(const char *s,int x,int y,int w,int h,SDL_Color c,int tiny){SDL_Rect b={x,y,w,h};SDL_RenderSetClipRect(renderer,&b);text(s,x,y,c,tiny);SDL_RenderSetClipRect(renderer,NULL);}
/* Scritta centrata nel riquadro: se non ci sta si rimpicciolisce, non si taglia. */
static void label(const char *s,SDL_Rect r,SDL_Color c,int tiny){
 if(!s||!*s)return;
 int tw,th;SDL_Texture *t=glyphs(s,c,tiny,&tw,&th);if(!t)return;
 float k=fminf(1,fminf((float)(r.w+(TEXT_SCALE==2?6:0))/tw,(float)(r.h+4)/th));int w=(int)(tw*k),h=(int)(th*k);SDL_Rect b=crisp((SDL_Rect){r.x+(r.w-w)/2,r.y+(r.h-h)/2,w,h});SDL_RenderCopy(renderer,t,NULL,&b);
}
/* Come label, ma appoggiata a sinistra. */
static void label_left(const char *s,SDL_Rect r){int w,h;SDL_Texture *t=glyphs(s,white,1,&w,&h);if(!t)return;if(w<r.w)r.w=w;r.h=h;r=crisp(r);SDL_RenderCopy(renderer,t,NULL,&r);}
static int inside(SDL_Rect r,int x,int y){return x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h;}
/* Casella numero i di una fila di n, tutte uguali, con 4 punti di spazio. */
static SDL_Rect cell(SDL_Rect row,int n,int i){int w=(row.w-4*(n-1))/n,used=w*n+4*(n-1);return (SDL_Rect){row.x+(row.w-used)/2+i*(w+4),row.y,w,row.h};}
static int cell_at(SDL_Rect row,int n,int x,int y){for(int i=0;i<n;i++)if(inside(cell(row,n,i),x,y))return i;return -1;}
static void tinted_button(const char *s,SDL_Rect r,int on,int cr,int cg,int cb,int tiny){
 if(on){cr=cr*3/2+20;cg=cg*3/2+20;cb=cb*3/2+20;}fill(r.x,r.y,r.w,r.h,cr>255?255:cr,cg>255?255:cg,cb>255?255:cb);color(on?215:113,on?255:132,on?232:124,255);SDL_RenderDrawRect(renderer,&r);
 label(s,(SDL_Rect){r.x+3,r.y+2,r.w-6,r.h-4},on?(SDL_Color){255,255,255,255}:white,tiny);
}
static void box_button(const char *s,SDL_Rect r,int on,int tiny){fill(r.x,r.y,r.w,r.h,on?34:20,on?82:28,on?60:30);color(on?96:113,on?232:132,on?160:124,255);SDL_RenderDrawRect(renderer,&r);label(s,(SDL_Rect){r.x+3,r.y+2,r.w-6,r.h-4},on?green:white,tiny);}
static void button(const char *s,int x,int y,int w,int h,int on){box_button(s,(SDL_Rect){x,y,w,h},on,1);}
static const int pad_colors[4][3]={{29,100,70},{34,78,116},{116,88,37},{103,51,99}};
/* Nome e stato del pad p per il deck i: uguale su PC e console. */
static int pad_state(int i,int p,char *s,size_t cap){
 View *v=&view[i];static const char *jumps[]={"-1","-2","-4","-8","+1","+2","+4","+8"};
 if(v->pad_mode==0){snprintf(s,cap,"CUE %d",p+1);return v->hot[p]>=0;}
 if(v->pad_mode==1){snprintf(s,cap,"%s",fx_names[p]);return v->effects[p]&&v->fx_enabled;}
 if(v->pad_mode==2){snprintf(s,cap,"%s BEAT",jumps[p]);return 0;}
 snprintf(s,cap,"SAMPLE %d",p+1);audio_lock(&audio);int on=audio.sample[p].pcm!=NULL;audio_unlock(&audio);return on;
}
static const char *track_title(int i,char *out,size_t cap){if(!view[i].track)return T("CARICA BRANO");snprintf(out,cap,"%s",view[i].track->name);if(audio_supported(out))*strrchr(out,'.')=0;return out;}
static void snapshot(void){audio_lock(&audio);mix_cross=audio.cross;mix_master=audio.master;mix_peak=audio.peak;for(int i=0;i<2;i++){AudioDeck *d=&audio.deck[i];View *v=&view[i];v->track=d->track;v->position=d->position;v->cue=d->cue;memcpy(v->hot,d->hot,sizeof(v->hot));v->loop_start=d->loop_start;v->loop_end=d->loop_end;v->playing=d->playing;v->loop=d->loop;v->pad_mode=d->pad_mode;v->fx=d->fx;v->pitch=d->pitch;v->gain=d->gain;v->volume=d->volume;memcpy(v->eq,d->eq,sizeof(v->eq));v->wet=d->wet;v->filter=d->filter;v->peak=d->peak;v->delay_on=d->delay_on;v->scratching=d->scratching;v->fx_enabled=d->fx_enabled;v->feedback=d->feedback;v->delay_seconds=d->delay_seconds;v->sweep=d->sweep;v->kill=d->kill;v->keylock=d->keylock;v->echo=d->echo_out>0;for(int e=0;e<8;e++)v->effects[e]=audio_fx_active(d,e);}audio_unlock(&audio);}
static int compare_paths(const void *a,const void *b){return SDL_strcasecmp(a,b);}
static int deck_load_progress(int i){DeckUI *u=&decks[i];if(u->job)return SDL_AtomicGet(&u->job->progress);if(u->changing)return 100;return -1;}
static int compare_browser(const void *a,const void *b){const BrowserEntry *x=a,*y=b;if(x->directory!=y->directory)return y->directory-x->directory;return SDL_strcasecmp(x->name,y->name);}
static int browser_add(const char *name,const char *path,int directory){if(browser_count>=MAX_BROWSER_ENTRIES)return 0;BrowserEntry *e=&browser_entries[browser_count++];snprintf(e->name,sizeof(e->name),"%s",name);snprintf(e->path,sizeof(e->path),"%s",path);e->directory=directory;return 1;}
static void browser_state_filename(char *path,size_t cap){
#ifdef __vita__
 snprintf(path,cap,"ux0:/data/vitadj/browser-state.txt");mkdir("ux0:/data",0777);mkdir("ux0:/data/vitadj",0777);
#elif defined(__PSP__)
 snprintf(path,cap,"ms0:/PSP/GAME/VitaDJ/browser-state.txt");mkdir("ms0:/PSP/GAME/VitaDJ",0777);
#else
 snprintf(path,cap,"vitadj-browser.txt");
#endif
}
static void browser_state_save(void){char file[256];browser_state_filename(file,sizeof(file));FILE *f=fopen(file,"w");if(!f)return;for(int i=0;i<2;i++)fprintf(f,"%d\n%s\n",browser_saved_root[i],browser_saved_path[i]);fclose(f);}
static void browser_state_load(void){char file[256],line[1100];browser_state_filename(file,sizeof(file));FILE *f=fopen(file,"r");if(!f)return;for(int i=0;i<2;i++){if(!fgets(line,sizeof(line),f))break;browser_saved_root[i]=atoi(line)!=0;if(!fgets(browser_saved_path[i],sizeof(browser_saved_path[i]),f))break;browser_saved_path[i][strcspn(browser_saved_path[i],"\r\n")]=0;if(!browser_saved_root[i]){DIR *d=opendir(browser_saved_path[i]);if(!d){browser_saved_root[i]=1;browser_saved_path[i][0]=0;}else closedir(d);}}fclose(f);}
#ifdef __vita__
#define SETTINGS_FILE "ux0:/data/vitadj/vitadj-settings.txt"
#define LANGUAGE_FILE "ux0:/data/vitadj/vitadj-language.txt"
#define QUEUE_FILE "ux0:/data/vitadj/vitadj-queue.txt"
#define UPDATE_FILE "ux0:/data/vitadj/vitadj-update.txt"
#elif defined(__PSP__)
#define SETTINGS_FILE "ms0:/PSP/GAME/VitaDJ/vitadj-settings.txt"
#define LANGUAGE_FILE "ms0:/PSP/GAME/VitaDJ/vitadj-language.txt"
#define QUEUE_FILE "ms0:/PSP/GAME/VitaDJ/vitadj-queue.txt"
#define UPDATE_FILE "ms0:/PSP/GAME/VitaDJ/vitadj-update.txt"
#else
#define SETTINGS_FILE "vitadj-settings.txt"
#define LANGUAGE_FILE "vitadj-language.txt"
#define QUEUE_FILE "vitadj-queue.txt"
#define UPDATE_FILE "vitadj-update.txt"
#endif
static void library_filename(char *path,size_t cap){
#ifdef __vita__
 snprintf(path,cap,"ux0:/data/vitadj/library.tsv");mkdir("ux0:/data",0777);mkdir("ux0:/data/vitadj",0777);
#elif defined(__PSP__)
 snprintf(path,cap,"ms0:/PSP/GAME/VitaDJ/library.tsv");mkdir("ms0:/PSP/GAME/VitaDJ",0777);
#else
 snprintf(path,cap,"vitadj-library.tsv");
#endif
}
static void library_load_track(Track *t,double *cue_pos,double hot[8]){*cue_pos=0;for(int i=0;i<8;i++)hot[i]=-1;if(!t)return;char file[256],line[1400];library_filename(file,sizeof(file));FILE *f=fopen(file,"r");if(!f)return;while(fgets(line,sizeof(line),f)){char *tab=strchr(line,'\t');if(!tab)continue;*tab++=0;if(strcmp(line,t->path))continue;float bpm;double beat,cue_value,h[8];int version=0;int n=sscanf(tab,"%f\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%d",&bpm,&beat,&cue_value,&h[0],&h[1],&h[2],&h[3],&h[4],&h[5],&h[6],&h[7],&version);if(n>=11&&isfinite(bpm)&&isfinite(beat)&&isfinite(cue_value)){/* Le righe senza versione hanno i BPM della vecchia analisi, sbagliati: si tengono solo i cue. */if(version>=2&&bpm>=60&&bpm<=200){t->bpm=bpm;t->beat=fmax(0,fmin(beat,t->frames-1));}*cue_pos=fmax(0,fmin(cue_value,t->frames-1));for(int i=0;i<8;i++)hot[i]=isfinite(h[i])&&h[i]>=0&&h[i]<t->frames?h[i]:-1;}break;}fclose(f);}
static void library_store_deck(int index){if(index<0||index>1)return;char file[256],temp[300];double cue_value,hot[8];float bpm;double beat;char path[1024];audio_lock(&audio);AudioDeck *d=&audio.deck[index];if(!d->track||!d->track->path[0]){audio_unlock(&audio);return;}snprintf(path,sizeof(path),"%s",d->track->path);bpm=d->track->bpm;beat=d->track->beat;cue_value=d->cue;memcpy(hot,d->hot,sizeof(hot));audio_unlock(&audio);library_filename(file,sizeof(file));snprintf(temp,sizeof(temp),"%s.tmp",file);FILE *in=fopen(file,"r"),*out=fopen(temp,"w");if(!out){if(in)fclose(in);return;}char line[1400];while(in&&fgets(line,sizeof(line),in)){char *tab=strchr(line,'\t');if(tab){*tab=0;int same=!strcmp(line,path);*tab='\t';if(same)continue;}fputs(line,out);}if(in)fclose(in);fprintf(out,"%s\t%.5f\t%.3f\t%.3f",path,bpm,beat,cue_value);for(int i=0;i<8;i++)fprintf(out,"\t%.3f",hot[i]);fputs("\t2\n",out);int ok=fclose(out)==0;if(ok)rename(temp,file);else remove(temp);}
/* La Vita dice gia' nell'elenco se una voce e' una cartella. Chiederlo alla scheda per ogni voce
   bloccava i comandi per secondi nelle cartelle piene, come ux0:data. */
static int entry_is_directory(const struct dirent *e,const char *path){
#ifdef __vita__
 (void)path;return SCE_S_ISDIR(e->d_stat.st_mode);
#else
 struct stat st;return !audio_supported(e->d_name)&&!stat(path,&st)&&S_ISDIR(st.st_mode);
#endif
}
static void browser_refresh(void){browser_count=browser_selection=0;if(browser_root){
#ifdef __PSP__
 const char *mounts[]={"ms0:/","ef0:/",NULL};
#else
 const char *home=getenv("HOME");const char *pc_mounts[]={music_dir,home?home:"/","/media","/",NULL};
 const char *vita_mounts[]={"ux0:/","uma0:/","imc0:/","xmc0:/","ur0:/",NULL};const char **mounts=HANDHELD_UI?vita_mounts:pc_mounts;
#endif
 for(int i=0;mounts[i];i++){DIR *d=opendir(mounts[i]);if(d){closedir(d);browser_add(mounts[i],mounts[i],1);}}
 }else{browser_add("..","..",1);DIR *d=opendir(browser_path);if(!d)return;struct dirent *de;while((de=readdir(d))&&browser_count<MAX_BROWSER_ENTRIES){if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;char path[1024];size_t plen=strlen(browser_path);int n=snprintf(path,sizeof(path),"%s%s%s",browser_path,plen&&browser_path[plen-1]=='/'?"":"/",de->d_name);if(n<0||n>=(int)sizeof(path))continue;if(entry_is_directory(de,path))browser_add(de->d_name,path,1);else{if(audio_supported(de->d_name))browser_add(de->d_name,path,0);}}closedir(d);qsort(browser_entries,(size_t)browser_count,sizeof(browser_entries[0]),compare_browser);}}
static void browser_path_remember(void){browser_saved_root[active]=browser_root;snprintf(browser_saved_path[active],sizeof(browser_saved_path[active]),"%s",browser_path);browser_state_save();}
/* Rimette la selezione dov'era: sulla cartella da cui si esce o sull'ultimo brano caricato. */
static char browser_last[2][1024];static int queue_view;
static void browser_select(const char *path){for(int i=0;i<browser_count;i++)if(!strcmp(browser_entries[i].path,path)){browser_selection=i;return;}}
static void browser_open(void){browser_root=browser_saved_root[active];snprintf(browser_path,sizeof(browser_path),"%s",browser_saved_path[active]);browser_refresh();browser_select(browser_last[active]);queue_view=0;browsing=1;}
static void browser_parent(void){if(browser_root)return;char left[1024];snprintf(left,sizeof(left),"%s",browser_path);char *slash=strrchr(browser_path,'/');if(slash&&slash>browser_path+4)*slash=0;else{browser_path[0]=0;browser_root=1;}browser_refresh();browser_select(left);browser_path_remember();}
static void browser_activate(int n){if(n<0||n>=browser_count)return;BrowserEntry e=browser_entries[n];if(e.directory){if(browser_root){snprintf(browser_path,sizeof(browser_path),"%s",e.path);browser_root=0;}else if(!strcmp(e.name,"..")){browser_parent();return;}else snprintf(browser_path,sizeof(browser_path),"%s",e.path);browser_refresh();browser_path_remember();return;}browser_path_remember();snprintf(browser_last[active],sizeof(browser_last[active]),"%s",e.path);load(active,e.path);browsing=0;}
static void scan(const char *name){char dir[1024];full_path(name,dir,sizeof(dir));DIR *d=opendir(dir);if(!d)return;struct dirent *e;while((e=readdir(d))&&track_count<MAX_TRACKS){if(audio_supported(e->d_name)){int k=snprintf(tracks[track_count],1024,"%s/%s",dir,e->d_name);if(k<1024)track_count++;}}closedir(d);qsort(tracks,(size_t)track_count,sizeof(tracks[0]),compare_paths);}
/* Lo stesso file deve avere sempre lo stesso nome, altrimenti finisce due volte in coda. */
static void full_path(const char *in,char *out,size_t cap){
#if !HANDHELD_UI
 char *real=realpath(in,NULL);if(real){snprintf(out,cap,"%s",real);free(real);return;}
#endif
 snprintf(out,cap,"%s",in);
}
/* ---- Aggiornamenti: di suo accesi, si spengono nella pagina About. ---- */
static int update_auto=1,update_told,update_reboot;
static void update_load(void){char s[8]="";FILE *f=fopen(UPDATE_FILE,"r");if(f){if(fscanf(f,"%7s",s)!=1)s[0]=0;fclose(f);}update_auto=strcmp(s,"no")!=0;if(update_auto)update_start();}
static void update_toggle(void){update_auto=!update_auto;FILE *f=fopen(UPDATE_FILE,"w");if(f){fprintf(f,"%s\n",update_auto?"si":"no");fclose(f);}if(update_auto)update_start();}
/* Vita: chiude tutto per bene e riparte con la versione nuova. PC: apre la pagina da cui scaricarla. */
static void update_go(void){char v[16];UpdateState s=update_state(v);if(s==UPDATE_READY){if(recording.on){message("Prima ferma la registrazione con REC");return;}update_reboot=1;running=0;}else if(s==UPDATE_AVAILABLE)SDL_OpenURL(UPDATE_PROJECT "/releases/latest");}
static const char *update_text(char *out,size_t cap){char v[16];switch(update_state(v)){
 case UPDATE_CHECKING:return T("Cerco una versione nuova...");case UPDATE_CURRENT:return T("Hai l'ultima versione");
 case UPDATE_DOWNLOADING:return T("Scarico la versione nuova...");case UPDATE_ERROR:return T("Aggiornamento non riuscito: riprovo al prossimo avvio");
 case UPDATE_READY:snprintf(out,cap,T("Versione %s pronta: parte al prossimo avvio"),v);return out;
 case UPDATE_AVAILABLE:snprintf(out,cap,T("C'e' la versione %s da scaricare"),v);return out;default:return "";}}
static void update_watch(void){char v[16],s[120];UpdateState now=update_state(v);update_idle(!recording.on&&!view[0].playing&&!view[1].playing&&!decks[0].job&&!decks[1].job&&!decks[0].changing&&!decks[1].changing);if(!update_told&&(now==UPDATE_READY||now==UPDATE_AVAILABLE)){update_told=1;message(update_text(s,sizeof(s)));}}
static SDL_Rect update_auto_box(SDL_Rect r){return (SDL_Rect){r.x+24,r.y+r.h/12+306,420,34};}
static SDL_Rect update_go_box(SDL_Rect r){return (SDL_Rect){r.x+460,r.y+r.h/12+306,r.w-484,34};}
static int about_click(SDL_Rect r,int x,int y){if(KEYS_ONLY)return 0;if(inside(update_auto_box(r),x,y)){update_toggle();return 1;}char v[16];UpdateState s=update_state(v);if((s==UPDATE_READY||s==UPDATE_AVAILABLE)&&inside(update_go_box(r),x,y)){update_go();return 1;}return 0;}
/* ---- La coda: la scaletta che AUTO suona, un disco dopo l'altro. `selection` e' l'ultimo brano preso (-1: nessuno). ---- */
static int queue_sel,queue_dirty;static Uint32 clear_asked;
static int queue_find(const char *name){char path[1024];full_path(name,path,sizeof(path));for(int i=0;i<track_count;i++)if(!strcmp(tracks[i],path))return i;return -1;}
/* 1 aggiunto, 0 c'era gia', -1 coda piena */
static int queue_put(const char *name){if(queue_find(name)>=0)return 0;if(track_count>=MAX_TRACKS)return -1;full_path(name,tracks[track_count++],sizeof(tracks[0]));queue_dirty=1;return 1;}
static void queue_add(const char *name){int k=queue_put(name);message(k>0?"Brano aggiunto alla coda":k?"Coda piena: massimo 256 brani":"Il brano e' gia' in coda");}
static void queue_add_folder(void){int added=0,full=0;for(int i=0;i<browser_count&&!full;i++)if(!browser_entries[i].directory){int k=queue_put(browser_entries[i].path);if(k>0)added++;else if(k<0)full=1;}
 if(full)message("Coda piena: massimo 256 brani");else{char s[96];snprintf(s,sizeof(s),T("Aggiunti alla coda: %d"),added);message(s);}}
/* Il prossimo brano, saltando quello che sta gia' suonando. Finita la scaletta si ricomincia dall'inizio. */
static int queue_next(const char *playing){if(!track_count)return -1;int next=0;for(int k=0;k<track_count;k++){next=(selection+1+k)%track_count;if(!playing||strcmp(tracks[next],playing))break;}return next;}
static void queue_remove(int n){if(n<0||n>=track_count)return;memmove(tracks[n],tracks[n+1],(size_t)(track_count-n-1)*sizeof(tracks[0]));track_count--;if(selection>=n)selection--;if(queue_sel>=track_count)queue_sel=track_count?track_count-1:0;queue_dirty=1;}
static void queue_move(int by){int a=queue_sel,b=a+by;if(a<0||a>=track_count||b<0||b>=track_count)return;static char hold[1024];memcpy(hold,tracks[a],sizeof(hold));memcpy(tracks[a],tracks[b],sizeof(hold));memcpy(tracks[b],hold,sizeof(hold));if(selection==a)selection=b;else if(selection==b)selection=a;queue_sel=b;queue_dirty=1;}
static void queue_clear(void){Uint32 now=SDL_GetTicks();if(!track_count)return;if(!clear_asked||now-clear_asked>3000){clear_asked=now?now:1;return;}clear_asked=0;track_count=queue_sel=0;selection=-1;queue_dirty=1;}
/* Coda vuota e AUTO acceso: si prendono i brani della cartella di quello che suona, o quella della musica. */
static void queue_fallback(void){if(track_count)return;char dir[1024];snprintf(dir,sizeof(dir),"%s",music_dir);for(int i=0;i<2;i++)if(view[i].track&&view[i].track->path[0]&&(view[i].playing||!view[1-i].playing)){char *slash;snprintf(dir,sizeof(dir),"%s",view[i].track->path);slash=strrchr(dir,'/');if(slash)*slash=0;}scan(dir);selection=-1;for(int i=0;i<2;i++)if(view[i].track&&view[i].playing&&queue_find(view[i].track->path)>=0)selection=queue_find(view[i].track->path);}
/* AUTO acceso coi dischi fermi: parte il brano gia' pronto sul deck, altrimenti il primo della coda che esiste ancora. */
static void queue_start(void){
 snapshot();for(int i=0;i<2;i++)if(view[i].playing||decks[i].job||decks[i].changing)return;
 audio_lock(&audio);AudioDeck *d=&audio.deck[active];int ready=d->track&&d->position<d->track->frames-DJ_RATE*10.;if(ready)d->playing=1;audio.cross=(float)active;audio_unlock(&audio);if(ready)return;
 for(int k=0;k<track_count&&!decks[active].job;k++){selection=queue_next(NULL);load(active,tracks[selection]);}
}
static void queue_save(void){queue_dirty=0;FILE *f=fopen(QUEUE_FILE,"w");if(!f)return;for(int i=0;i<track_count;i++)fprintf(f,"%s\n",tracks[i]);fclose(f);}
static void queue_load(void){track_count=0;selection=-1;FILE *f=fopen(QUEUE_FILE,"r");if(!f)return;char line[1100];while(track_count<MAX_TRACKS&&fgets(line,sizeof(line),f)){line[strcspn(line,"\r\n")]=0;if(line[0]&&strlen(line)<sizeof(tracks[0]))snprintf(tracks[track_count++],sizeof(tracks[0]),"%.1023s",line);}fclose(f);}
static void list_key(SDL_Keycode key);static void list_click(int x,int y);
static int decode_job(void *data){LoadJob *j=data;
#ifdef __PSP__
 sceKernelChangeThreadPriority(sceKernelGetThreadId(),48);/* SDL qui sbaglia: LOW sulla PSP vorrebbe dire quasi il massimo */
#else
 SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
#endif

#ifdef __vita__
 sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(),SCE_KERNEL_CPU_MASK_USER_2);
#endif
 j->result=track_decode_progress(j->path,j->error,sizeof(j->error),&j->progress);SDL_AtomicSet(&j->done,1);return 0;}
static void load(int i,const char *path){DeckUI *u=&decks[i];if(u->job||u->changing){message("Cambio disco in corso");automix_loading[i]=0;return;}size_t n=strlen(path);struct stat st;if(n>=1024||!audio_supported(path)||stat(path,&st)||!S_ISREG(st.st_mode)){message(HANDHELD_PSP?T("Scegli un file MP3"):T("Formati: MP3, WAV, AIFF, FLAC, OGG, OPUS"));automix_loading[i]=0;return;}
 LoadJob *j=calloc(1,sizeof(*j));if(!j){message("Memoria insufficiente");automix_loading[i]=0;return;}j->autoplay=!automix_loading[i]&&!view[1-i].playing;automix_loading[i]=0;full_path(path,j->path,sizeof(j->path));j->thread=SDL_CreateThread(decode_job,"decodifica",j);if(!j->thread){free(j);message("Impossibile avviare il decoder");return;}u->job=j;message("Caricamento e analisi del brano...");}
static void choose_file(void){
#if defined(__linux__) && !defined(__vita__) && !defined(__PSP__)
 if(KEYS_ONLY){browser_open();return;}
 if(picker_deck>=0)return;
 char error[256];if(picker_open(error,sizeof(error)))picker_deck=active;else{message(error);browser_open();}
#else
 browser_open();
#endif
}
static void toggle(void){if(decks[active].changing){decks[active].autoplay=!decks[active].autoplay;return;}audio_lock(&audio);AudioDeck *d=&audio.deck[active];if(d->track&&!decks[active].changing)d->playing=!d->playing;audio_unlock(&audio);}
static void stop_deck(void){decks[active].autoplay=0;gestures[active].source=0;audio_lock(&audio);audio_scratch_end(&audio.deck[active]);AudioDeck *d=&audio.deck[active];d->playing=d->loop=0;audio_seek(d,0);audio_unlock(&audio);}
static void cue(int set){audio_lock(&audio);AudioDeck *d=&audio.deck[active];if(d->track){if(!set&&!d->playing&&!d->scratching&&fabs(d->position-d->cue)>1)set=1;if(set)d->cue=d->position;else{d->loop=0;audio_seek(d,d->cue);d->playing=0;}}audio_unlock(&audio);if(set){library_store_deck(active);message("Punto CUE fissato qui");}}
/* CUE: da fermo fissa il punto, mentre suona torna al punto e si ferma. */
static double beat_frames(const AudioDeck *d){float bpm=d->track&&d->track->bpm>0?d->track->bpm:120;return DJ_RATE*60./bpm;}
static void tap_tempo(void){Uint32 now=SDL_GetTicks();float delta=(now-last_tap[active])/1000.f;last_tap[active]=now;if(delta>.25f&&delta<1.5f){tap_period[active]=tap_period[active]?tap_period[active]*.6f+delta*.4f:delta;audio_lock(&audio);int loaded=audio.deck[active].track!=NULL;if(loaded){audio.deck[active].track->bpm=60/tap_period[active];audio.deck[active].track->beat=audio.deck[active].position;}audio_unlock(&audio);if(loaded)library_store_deck(active);message("Tap tempo: BPM aggiornato");}else{tap_period[active]=0;message("Batti il tempo almeno due volte");}}
static void grid_adjust(float bpm_delta,int beat_steps){char label[80];audio_lock(&audio);Track *t=audio.deck[active].track;if(t){if(bpm_delta&&t->bpm>0)t->bpm=clamp(t->bpm+bpm_delta,60,200);if(beat_steps&&t->bpm>0)t->beat=fmax(0,t->beat+beat_steps*DJ_RATE*60./t->bpm/16.);snprintf(label,sizeof(label),"Beatgrid: BPM %.1f",t->bpm);}audio_unlock(&audio);if(t){library_store_deck(active);message(label);}else message("Carica un brano per modificare il beatgrid");}
/* Il loop parte dalla battuta piu' vicina, cosi' resta a tempo anche se si preme un po' prima o dopo. */
static void loop_toggle(void){
 audio_lock(&audio);AudioDeck *d=&audio.deck[active];float *beats=&decks[active].loop_beats;if(*beats<=0)*beats=4;
 if(d->loop)d->loop=0;
 else if(d->track){double beat=beat_frames(d),start=d->position;if(d->track->bpm>0){double unit=*beats<1?beat**beats:beat;start=d->track->beat+floor((start-d->track->beat)/unit+.5)*unit;if(start<0)start+=unit;}
  d->loop_start=start;d->loop_end=fmin(d->track->frames-2,start+beat**beats);d->loop=d->loop_end-start>64;}
 audio_unlock(&audio);
}
static void loop_scale(float k){
 audio_lock(&audio);AudioDeck *d=&audio.deck[active];float *beats=&decks[active].loop_beats;if(*beats<=0)*beats=4;
 *beats=clamp(*beats*k,.5f,16);if(d->loop&&d->track)d->loop_end=fmin(d->track->frames-2,d->loop_start+beat_frames(d)**beats);
 audio_unlock(&audio);
}
static const char *loop_name(int i,char *s,size_t cap){float b=decks[i].loop_beats>0?decks[i].loop_beats:4;if(b<1)snprintf(s,cap,"LOOP 1/2");else snprintf(s,cap,"LOOP %.0f",b);return s;}
/* Comandi rapidi, uno per deck: bassi via, uscita con eco, tonalita' bloccata. */
static void kill_toggle(int i){audio_lock(&audio);audio.deck[i].kill=!audio.deck[i].kill;audio_unlock(&audio);}
static void echo_exit(int i){audio_lock(&audio);int ok=audio.deck[i].playing;audio_echo_out(&audio.deck[i]);audio_unlock(&audio);message(ok?T("Uscita con eco"):T("ECHO OUT: il brano deve suonare"));}
static void keylock_toggle(int i){if(HANDHELD_PSP){message("KEY LOCK: non disponibile sulla PSP");return;}audio_lock(&audio);int on=audio.deck[i].keylock=!audio.deck[i].keylock;audio_unlock(&audio);message(on?T("Tonalita' bloccata: il pitch cambia solo la velocita'"):T("Tonalita' libera: segue il pitch"));}
static void jump(int beats){audio_lock(&audio);AudioDeck *d=&audio.deck[active];d->loop=0;audio_seek(d,d->position+beat_frames(d)*beats);audio_unlock(&audio);}
/* Velocita' che porta d al tempo di other. Vale anche il doppio o la meta' (87 e 174 vanno insieme). 0 = BPM sconosciuti. */
static double tempo_ratio(const AudioDeck *d,const AudioDeck *other,double *multiple){
 *multiple=1;if(!d->track||!other->track||d->track->bpm<=0||other->track->bpm<=0)return 0;
 double ratio=other->track->bpm*other->pitch/d->track->bpm;while(ratio>1.4142){ratio*=.5;*multiple*=.5;}while(ratio<.7071){ratio*=2;*multiple*=2;}return ratio;
}
/* Porta d a tempo con other, spostandolo di mezza battuta al massimo. Ritorna 0 se i tempi sono troppo lontani. */
static int align_deck(AudioDeck *d,const AudioDeck *other,double tolerance){
 double multiple,ratio=tempo_ratio(d,other,&multiple);if(ratio<=0||fabs(ratio-1)>tolerance)return 0;
 d->pitch=(float)ratio;double beat=beat_frames(d),otherbeat=beat_frames(other)/multiple;
 double shift=(other->position-other->track->beat)/otherbeat-(d->position-d->track->beat)/beat;shift-=floor(shift+.5);
 double target=d->position+shift*beat;if(target<0)target+=beat;audio_seek(d,target);return 1;
}
static void sync_deck(void){audio_lock(&audio);AudioDeck *d=&audio.deck[active],*other=&audio.deck[1-active];double multiple,ratio=tempo_ratio(d,other,&multiple);int ok=align_deck(d,other,.2);audio_unlock(&audio);message(ok?T("SYNC: tempo e battute allineati"):ratio>0?T("SYNC: tempi troppo diversi, brano lasciato com'era"):T("SYNC richiede due brani con BPM rilevabile"));}
/* ---- La serata: REC registra il suono e scrive la scaletta dei brani che il pubblico ha sentito. ---- */
static struct {const Track *track;double since;float heard,quiet;int noted;} on_air[2];
static int space_told;
static void record_clock(char *out,size_t cap,double seconds){int t=(int)seconds;snprintf(out,cap,"%d:%02d:%02d",t/3600,t/60%60,t%60);}
static void record_toggle(void){
 if(recording.on){char clock[24],s[320];record_clock(clock,sizeof(clock),recording_seconds(&audio));int ok=recording_stop(&recording,&audio);snprintf(s,sizeof(s),"%s  %s",clock,recording.path);message(ok?s:T("Errore durante la registrazione"));}
 else{char error[256];memset(on_air,0,sizeof(on_air));space_told=0;if(recording_start(&recording,&audio,error,sizeof(error)))message("Registrazione avviata");else message(error);}
}
/* Cosa si legge mentre registra: tempo, spazio e brani. */
static const char *record_text(char *out,size_t cap){
 char clock[24],room[40]="";record_clock(clock,sizeof(clock),recording_seconds(&audio));int left=recording_minutes_left(&recording);
 if(left>=0){char much[24];if(left>=120)snprintf(much,sizeof(much),"%d h",left/60);else snprintf(much,sizeof(much),"%d min",left);snprintf(room,sizeof(room),T("spazio: %s"),much);}
 snprintf(out,cap,T("REC %s   %s   brani: %d"),clock,room,recording.tracks);return out;
}
static void record_watch(float dt){
 if(!recording.on)return;
 int state=recording_state(&recording);
 if(state!=RECORD_OK){recording_stop(&recording,&audio);message(state==RECORD_FULL?"Memoria piena: registrazione salvata e chiusa":"Registrazione interrotta: la scheda non risponde");return;}
 int left=recording_minutes_left(&recording);if(left>=0&&left<10&&!space_told){space_told=1;message("Attenzione: meno di 10 minuti di spazio per registrare");}
 double now=recording_seconds(&audio);
 for(int i=0;i<2;i++){
  View *v=&view[i];float weight=i?sinf(mix_cross*1.570796327f):cosf(mix_cross*1.570796327f);
  if(on_air[i].track!=v->track){memset(&on_air[i],0,sizeof(on_air[i]));on_air[i].track=v->track;}
  if(!v->track||on_air[i].noted)continue;
  /* In scaletta entra chi si sente per otto secondi, con l'ora di quando e' entrato: un assaggio non conta. */
  if(v->playing&&v->volume*weight>.1f){if(on_air[i].heard==0)on_air[i].since=now;on_air[i].heard+=dt;on_air[i].quiet=0;}
  else if(on_air[i].heard>0&&(on_air[i].quiet+=dt)>2)on_air[i].heard=on_air[i].quiet=0;
  if(on_air[i].heard>=8){char s[300];on_air[i].noted=1;recording_note(&recording,on_air[i].since,track_title(i,s,sizeof(s)));}
 }
}
static void pad(int n,int shifted){
 audio_lock(&audio);AudioDeck *d=&audio.deck[active];int mode=d->pad_mode;
 if(mode==0&&d->track){if(shifted)d->hot[n]=-1;else if(d->hot[n]<0)d->hot[n]=d->position;else{d->loop=0;audio_seek(d,d->hot[n]);d->playing=1;}}
 else if(mode==1){if(shifted)audio_fx_reset(d);else audio_fx_toggle(d,n);}

 audio_unlock(&audio);
 if(mode==0)library_store_deck(active);
 if(mode==2){static const int beats[8]={-1,-2,-4,-8,1,2,4,8};jump(beats[n]);}
 if(mode==3){int16_t *old=NULL;audio_lock(&audio);Sampler *q=&audio.sample[n];int exists=q->pcm!=NULL;if(shifted){old=q->pcm;q->pcm=NULL;q->frames=0;q->playing=0;}else if(exists){q->playing=!q->playing;q->position=0;}audio_unlock(&audio);free(old);if(!exists&&!shifted){char error[256];if(!audio_sampler_capture(&audio,n,active,error,sizeof(error)))message(error);else message("Campione di 2 secondi memorizzato");}}
}
/* Senza file la lingua e' quella del sistema; scelta a mano, resta salvata. */
static void language_load(void){char s[16]="";int wanted=-1;FILE *f=fopen(LANGUAGE_FILE,"r");if(f){if(fscanf(f,"%15s",s)==1)for(int k=0;k<LANGS;k++)if(!strcmp(s,lang_code(k)))wanted=k;fclose(f);}lang_set(wanted);}
static void language_step(int by){int k=lang_choice()+1+by;lang_set((k+LANGS+1)%(LANGS+1)-1);status_time=0;FILE *f=fopen(LANGUAGE_FILE,"w");if(!f){message("Impossibile salvare le impostazioni");return;}fprintf(f,"%s\n",lang_code(lang_choice()));fclose(f);}
static void save_settings(void){FILE *f=fopen(SETTINGS_FILE,"w");if(!f){message("Impossibile salvare le impostazioni");return;}audio_lock(&audio);fprintf(f,"%.4f %.4f\nCUE %.4f %.4f\n",audio.master,audio.cross,audio.cue_volume,audio.cue_mix);for(int i=0;i<2;i++){AudioDeck *d=&audio.deck[i];fprintf(f,"%.4f %.4f %.4f %.4f %.4f %.4f\n",d->gain,d->volume,d->eq[0],d->eq[1],d->eq[2],d->wet);}audio_unlock(&audio);fclose(f);message("Impostazioni salvate");}
static void cue_monitor(int deck){audio_lock(&audio);if(audio.split_cue&&audio.cue_deck==deck)audio.split_cue=0;else{audio.split_cue=1;audio.cue_deck=deck;}int enabled=audio.split_cue;audio_unlock(&audio);message(enabled?T("Split cue: master L / anteprima R"):T("Split cue disattivato"));}
static void restore_settings(void){FILE *f=fopen(SETTINGS_FILE,"r");if(!f)return;float v[2];if(fscanf(f,"%f %f",&v[0],&v[1])==2&&isfinite(v[0])&&isfinite(v[1])){audio.master=clamp(v[0],0,1);audio.cross=clamp(v[1],0,1);}float cue_volume,cue_mix;if(fscanf(f,"CUE %f %f",&cue_volume,&cue_mix)==2&&isfinite(cue_volume)&&isfinite(cue_mix)){audio.cue_volume=clamp(cue_volume,0,1);audio.cue_mix=clamp(cue_mix,0,1);}for(int i=0;i<2;i++){float x[6];if(fscanf(f,"%f %f %f %f %f %f",&x[0],&x[1],&x[2],&x[3],&x[4],&x[5])!=6)break;int valid=1;for(int j=0;j<6;j++)if(!isfinite(x[j]))valid=0;if(valid){AudioDeck *d=&audio.deck[i];d->gain=clamp(x[0],0,2);d->volume=clamp(x[1],0,1);for(int j=0;j<3;j++)d->eq[j]=clamp(x[j+2],0,2);d->wet=clamp(x[5],0,1);}}fclose(f);}
static void fullscreen(void){Uint32 f=SDL_GetWindowFlags(window);SDL_SetWindowFullscreen(window,f&SDL_WINDOW_FULLSCREEN_DESKTOP?0:SDL_WINDOW_FULLSCREEN_DESKTOP);}
static void action(SDL_Keycode key,int shifted){
 if(key==SDLK_ESCAPE){if(help)help=0;else if(config)config=0;else if(browsing)browsing=0;else running=0;return;}
 if((config||(help&&HANDHELD_ACTIVE))&&(key==SDLK_LEFT||key==SDLK_RIGHT)){language_step(key==SDLK_RIGHT?1:-1);return;}
 if(help==2){if(key==SDLK_y){update_toggle();return;}if(key==SDLK_SPACE||key==SDLK_RETURN){update_go();return;}}
 if(help&&(key==SDLK_i||(HANDHELD_ACTIVE&&key==SDLK_l))){help=help==2?1:2;return;}
 if(key==SDLK_F1||key==SDLK_h){help=!help;return;}
 if(browsing){list_key(key);return;}
 if(key>=SDLK_1&&key<=SDLK_8){pad((int)(key-SDLK_1),shifted);return;}
 switch(key){case SDLK_TAB:active=1-active;break;case SDLK_l:case SDLK_RETURN:choose_file();break;case SDLK_b:browser_open();break;
 case SDLK_SPACE:toggle();break;case SDLK_s:stop_deck();break;case SDLK_c:cue(shifted);break;case SDLK_y:sync_deck();break;case SDLK_x:if(HANDHELD_ACTIVE)expanded=!expanded;break;
 case SDLK_t:tap_tempo();break;
 case SDLK_o:loop_toggle();break;case SDLK_COMMA:loop_scale(.5f);break;case SDLK_PERIOD:loop_scale(2);break;
 case SDLK_k:kill_toggle(active);break;case SDLK_e:echo_exit(active);break;case SDLK_n:keylock_toggle(active);break;case SDLK_r:record_toggle();break;
 case SDLK_LEFTBRACKET:audio_lock(&audio);audio.cue_volume=clamp(audio.cue_volume-.05f,0,1);audio_unlock(&audio);break;case SDLK_RIGHTBRACKET:audio_lock(&audio);audio.cue_volume=clamp(audio.cue_volume+.05f,0,1);audio_unlock(&audio);break;case SDLK_SEMICOLON:audio_lock(&audio);audio.cue_mix=clamp(audio.cue_mix-.05f,0,1);audio_unlock(&audio);break;case SDLK_QUOTE:audio_lock(&audio);audio.cue_mix=clamp(audio.cue_mix+.05f,0,1);audio_unlock(&audio);break;
 case SDLK_f:fullscreen();break;case SDLK_a:automix_toggle();break;case SDLK_v:panel_mode=panel_mode==3?0:3;break;
 case SDLK_p:config=!config;break;case SDLK_m:audio_lock(&audio);audio.deck[active].pad_mode=(audio.deck[active].pad_mode+1)%4;audio_unlock(&audio);break;
 case SDLK_UP:case SDLK_DOWN:if(control_modifier)grid_adjust(key==SDLK_UP?.1f:-.1f,0);else{audio_lock(&audio);audio.deck[active].pitch=clamp(audio.deck[active].pitch+(key==SDLK_UP?.01f:-.01f),.5f,2);audio_unlock(&audio);}break;
 case SDLK_LEFT:case SDLK_RIGHT:if(control_modifier)grid_adjust(0,key==SDLK_RIGHT?1:-1);else jump(key==SDLK_LEFT?-4:4);break;
 default:break;}}
/* ---- Vista PC: posizioni usate sia per disegnare sia per il mouse ---- */
enum {PC_VOL_Y=160,PC_VOL_H=160,PC_EQ_Y=378,PC_EQ_H=86,PC_CROSS_Y=534,PC_CROSS_X0=394,PC_CROSS_X1=630,PC_PITCH_Y=143,PC_PITCH_H=173};
static const int pc_eq_x[2][3]={{382,424,466},{558,600,642}};
static SDL_Rect pc_row(int i,int y,int h){return (SDL_Rect){15+661*i,y,333,h};}
static SDL_Rect pc_transport(int i){return pc_row(i,406,42);}
static SDL_Rect pc_modes(int i){return pc_row(i,458,24);}
static SDL_Rect pc_pads(int i,int row){return pc_row(i,488+row*60,54);}
static SDL_Rect pc_effects(int i,int row){return pc_row(i,656+row*36,32);}
static SDL_Rect pc_tabs(void){return (SDL_Rect){428,160,168,28};}
static SDL_Rect pc_tool(int row){return (SDL_Rect){428,198+row*32,168,28};}
static SDL_Rect pc_bar(void){return (SDL_Rect){15,735,994,26};}
static SDL_Rect pc_percent(int i){return (SDL_Rect){296+661*i,350,54,24};}
static void pc_param(int y,const char *s,float value){label(s,(SDL_Rect){428,y,168,16},white,1);fill(428,y+18,168,6,8,14,15);fill(428,y+18,(int)(168*clamp(value,0,1)),6,61,171,119);fill(426+(int)(168*clamp(value,0,1)),y+15,4,12,208,224,207);}
static void stop_automix_by_hand(void){automix=0;auto_target=-1;auto_fade_active=0;auto_return=-1;}
static void drag_control(int kind,int x,int y){
 float tool=clamp((x-428)/168.f,0,1);
 audio_lock(&audio);switch(kind){case 0:audio.cross=clamp((x-PC_CROSS_X0)/(float)(PC_CROSS_X1-PC_CROSS_X0),0,1);stop_automix_by_hand();break;
 case 1:audio.master=clamp((PC_EQ_Y+PC_EQ_H-y)/(float)PC_EQ_H,0,1);break;
 case 2:case 3:audio.deck[kind-2].pitch=clamp(1.2f-(y-PC_PITCH_Y)/(float)PC_PITCH_H*.4f,.8f,1.2f);break;
 case 4:case 5:audio.deck[kind-4].volume=clamp((PC_VOL_Y+PC_VOL_H-y)/(float)PC_VOL_H,0,1);break;
 case 9:audio.deck[active].gain=clamp(1+(118-y)/30.f,0,2);break;
 case 14:case 15:{int i=kind-14;audio.deck[i].wet=clamp((x-(i?734:73))/206.f,0,1);break;}
 case 16:audio.deck[active].feedback=tool*.8f;break;
 case 17:audio.deck[active].delay_seconds=tool*.91f+.04f;break;
 case 18:audio.deck[active].filter=tool*2-1;break;
 case 40:case 41:{SDL_Rect r=cell(pc_tool(3),2,kind-40);float v=clamp((x-r.x-4)/(float)(r.w-8),0,1)*2-1;audio.deck[kind-40].sweep=fabsf(v)<.1f?0:v;break;}
 case 25:audio.cue_volume=tool;break;case 26:audio.cue_mix=tool;break;
 default:if(kind>=30&&kind<36)audio.deck[(kind-30)/3].eq[(kind-30)%3]=clamp((PC_EQ_Y+PC_EQ_H-y)/(float)PC_EQ_H*2,0,2);break;
 }audio_unlock(&audio);
}
static void begin_drag(int kind,int x,int y){drag=kind;drag_control(kind,x,y);}
static void seek_fraction(int i,float f){active=i;audio_lock(&audio);AudioDeck *d=&audio.deck[i];if(d->track){d->loop=0;audio_seek(d,clamp(f,0,1)*(d->track->frames-1));}audio_unlock(&audio);}
static void press_transport(int i,int b,int shifted){active=i;if(b==0)cue(shifted);else if(b==1)stop_deck();else if(b==2)toggle();else if(b==3)sync_deck();else if(b==4)loop_toggle();}
static void natural_pitch(int i){active=i;audio_lock(&audio);audio.deck[i].pitch=1;audio_unlock(&audio);message("Pitch a zero");}
static void click(int x,int y,int shifted){
 int n;
 if(help==2&&about_click((SDL_Rect){100,152,824,505},x,y))return;
 if(help){if(inside(ABOUT_PC,x,y))help=help==2?1:2;else help=0;return;}
 if(config){if(x<170||x>854||y<155||y>618){config=0;return;}if(y>270&&y<310)fullscreen();if(y>320&&y<360)record_toggle();if(y>370&&y<410)save_settings();if(y>420&&y<460){audio_lock(&audio);audio.master=.8f;audio.cross=.5f;for(int i=0;i<2;i++){audio.deck[i].gain=audio.deck[i].volume=audio.deck[i].pitch=1;audio.deck[i].sweep=0;audio.deck[i].kill=0;for(int j=0;j<3;j++)audio.deck[i].eq[j]=1;}audio_unlock(&audio);message("Mixer ripristinato");}if(y>470&&y<510)language_step(1);return;}
 if(browsing){list_click(x,y);return;}
 for(int i=0;i<2;i++){int dx=661*i,lx=x-dx;
  if(lx>=13&&lx<350&&y>=94&&y<125){active=i;choose_file();return;}
  if(abs(lx-323)<24&&y>=PC_PITCH_Y-8&&y<=PC_PITCH_Y+PC_PITCH_H+8){active=i;begin_drag(2+i,x,y);return;}
  if(inside(pc_percent(i),x,y)){natural_pitch(i);return;}
  if(inside(pc_row(i,378,20),x,y)){seek_fraction(i,(lx-15)/333.f);return;}
  if((n=cell_at(pc_transport(i),5,x,y))>=0){press_transport(i,n,shifted);return;}
  if((n=cell_at(pc_modes(i),4,x,y))>=0){active=i;audio_lock(&audio);audio.deck[i].pad_mode=n;audio_unlock(&audio);return;}
  for(int row=0;row<2;row++){
   if((n=cell_at(pc_pads(i,row),4,x,y))>=0){active=i;pad(n+row*4,shifted);return;}
   if((n=cell_at(pc_effects(i,row),4,x,y))>=0){active=i;audio_lock(&audio);audio_fx_toggle(&audio.deck[i],n+row*4);audio_unlock(&audio);return;}
  }
  if(y>=626&&y<650&&lx>=15&&lx<348){active=i;if(lx<65){audio_lock(&audio);audio.deck[i].fx_enabled=!audio.deck[i].fx_enabled;audio_unlock(&audio);}else if(lx>=288){audio_lock(&audio);audio_fx_reset(&audio.deck[i]);audio_unlock(&audio);}else begin_drag(14+i,x,y);return;}
  int mx=i?642:382;
  if(abs(x-mx)<24&&y>=100&&y<150){active=i;begin_drag(9,x,y);return;}
  if(abs(x-mx)<24&&y>=PC_VOL_Y-8&&y<=PC_VOL_Y+PC_VOL_H+8){active=i;begin_drag(4+i,x,y);return;}
  for(int j=0;j<3;j++)if(abs(x-pc_eq_x[i][j])<21&&y>=PC_EQ_Y-8&&y<=PC_EQ_Y+PC_EQ_H+8){active=i;begin_drag(30+i*3+j,x,y);return;}
 }
 if(abs(x-512)<22&&y>=PC_EQ_Y-8&&y<=PC_EQ_Y+PC_EQ_H+8){begin_drag(1,x,y);return;}
 if(y>=PC_CROSS_Y-24&&y<=PC_CROSS_Y+24&&x>=PC_CROSS_X0-12&&x<=PC_CROSS_X1+12){begin_drag(0,x,y);return;}
 if((n=cell_at(pc_tabs(),4,x,y))>=0){panel_mode=n;return;}
 if(x>=424&&x<600&&y>=194&&y<326){
  if(panel_mode==0){
   if((n=cell_at(pc_tool(0),3,x,y))>=0){if(n==1)loop_toggle();else loop_scale(n?2:.5f);}
   else if((n=cell_at(pc_tool(1),2,x,y))>=0)kill_toggle(n);
   else if((n=cell_at(pc_tool(2),2,x,y))>=0)echo_exit(n);
   else if((n=cell_at(pc_tool(3),2,x,y))>=0)begin_drag(40+n,x,y);}
  else if(panel_mode==2){for(int row=0;row<4;row++)if((n=cell_at(pc_tool(row),2,x,y))>=0){if(row==0)grid_adjust(n?.1f:-.1f,0);else if(row==1)grid_adjust(0,n?1:-1);else if(row==2)keylock_toggle(n);else tap_tempo();}}
  else if(panel_mode==1){if((n=cell_at(pc_tool(0),2,x,y))>=0)active=n;else if(y>=230)begin_drag(y<262?16:y<294?17:18,x,y);}
  else if(panel_mode==3&&y>=230&&y<294)begin_drag(y<262?25:26,x,y);
  return;
 }
 n=cell_at(pc_bar(),7,x,y);if(n==0)choose_file();else if(n==1)record_toggle();else if(n==2)automix_toggle();else if(n==3||n==4)cue_monitor(n-3);else if(n==5)config=1;else if(n==6)help=1;
}
static void pointer_down(float x,float y,int source,SDL_TouchID touch,SDL_FingerID finger,int shifted){
 if(HANDHELD_ACTIVE){if(!help&&!config&&!browsing){for(int i=0;i<2;i++){float cx,cy,d;vita_layout(i,&cx,&cy,&d);float r=d*.5f;if(platter_hit_ellipse(x,y,cx,cy,r,r)&&view[i].track&&!decks[i].changing&&!decks[i].job){ScratchGesture *g=&gestures[i];if(g->source)return;g->source=source;g->touch=touch;g->finger=finger;platter_drag_begin_scaled(&g->platter,x,y,cx,cy,r,r);active=i;audio_lock(&audio);audio_scratch_begin(&audio.deck[i]);audio_unlock(&audio);if(source==1)SDL_CaptureMouse(SDL_TRUE);return;}}}click_vita((int)x,(int)y,shifted);if(source==2&&drag>=0){touch_control=1;control_touch=touch;control_finger=finger;}return;}
 if(!help&&!config&&!browsing){for(int i=0;i<2;i++){float cx,cy,diameter;platter_layout(i,&cx,&cy,&diameter);float rx=diameter*.5f+4,ry=HANDHELD_ACTIVE?rx*handheld_scale_x/handheld_scale_y:rx;if(platter_hit_ellipse(x,y,cx,cy,rx,ry)&&view[i].track&&!decks[i].changing&&!decks[i].job){
 ScratchGesture *g=&gestures[i];if(g->source)return;g->source=source;g->touch=touch;g->finger=finger;platter_drag_begin_scaled(&g->platter,x,y,cx,cy,rx,ry);active=i;
 audio_lock(&audio);audio_scratch_begin(&audio.deck[i]);audio_unlock(&audio);if(source==1)SDL_CaptureMouse(SDL_TRUE);return;
 }}}
 click((int)x,(int)y,shifted);if(source==2&&drag>=0){touch_control=1;control_touch=touch;control_finger=finger;}
}
static int pointer_matches(const ScratchGesture *g,int source,SDL_TouchID touch,SDL_FingerID finger){return g->source==source&&(source==1||(g->touch==touch&&g->finger==finger));}
static void pointer_move(float x,float y,int source,SDL_TouchID touch,SDL_FingerID finger){
 for(int i=0;i<2;i++)if(pointer_matches(&gestures[i],source,touch,finger)){
 float delta=platter_drag_move_scaled(&gestures[i].platter,x,y);decks[i].angle=fmodf(decks[i].angle+delta*360/TAU+360,360);
 audio_lock(&audio);audio_scratch_move(&audio.deck[i],delta/TAU*(DJ_RATE*1.8));audio_unlock(&audio);return;
 }
 if(drag>=0&&(source==1||(touch_control&&control_touch==touch&&control_finger==finger))){if(HANDHELD_ACTIVE)drag_control_vita(drag,(int)x,(int)y);else drag_control(drag,(int)x,(int)y);}
}
static void pointer_up(int source,SDL_TouchID touch,SDL_FingerID finger){
 for(int i=0;i<2;i++)if(pointer_matches(&gestures[i],source,touch,finger)){audio_lock(&audio);audio_scratch_end(&audio.deck[i]);audio_unlock(&audio);gestures[i].source=0;}
 if(source==1){SDL_CaptureMouse(SDL_FALSE);drag=-1;}
 else if(touch_control&&control_touch==touch&&control_finger==finger){touch_control=0;drag=-1;}
}
static void controller_stick_axis(int deck,int axis,Sint16 value){
 if(deck<0||deck>1||axis<0||axis>1)return;
 stick_axes[deck][axis]=value;float sx=stick_axes[deck][0]/32768.f,sy=stick_axes[deck][1]/32768.f,mag=sqrtf(sx*sx+sy*sy);
 if(mag<.18f){if(stick_scratching[deck]){pointer_up(3,0,(SDL_FingerID)(100+deck));stick_scratching[deck]=0;}return;}
 float cx,cy,d;if(HANDHELD_ACTIVE)vita_layout(deck,&cx,&cy,&d);else platter_layout(deck,&cx,&cy,&d);float x=cx+sx*d*.38f,y=cy+sy*d*.38f;
 if(!stick_scratching[deck]){pointer_down(x,y,3,0,(SDL_FingerID)(100+deck),0);stick_scratching[deck]=gestures[deck].source==3;}
 else pointer_move(x,y,3,0,(SDL_FingerID)(100+deck));
}
static void release_pointers(void){for(int i=0;i<2;i++){if(gestures[i].source)pointer_up(gestures[i].source,gestures[i].touch,gestures[i].finger);stick_scratching[i]=0;stick_axes[i][0]=stick_axes[i][1]=0;}touch_control=0;drag=-1;SDL_CaptureMouse(SDL_FALSE);}
static void touch_coordinates(const SDL_TouchFingerEvent *f,float *x,float *y){
 /* Handheld rendering uses native Vita-sized coordinates. */
 *x=f->x*(HANDHELD_ACTIVE?960:W);*y=f->y*(HANDHELD_ACTIVE?544:H);
}
static void mouse_coordinates(int px,int py,float *x,float *y){
 /* The handheld preview canvas is drawn directly at 960x544. */
 *x=(float)px;*y=(float)py;if(handheld_preview==2){*x*=2;*y*=2;}
}

static float ease(float x){x=clamp(x,0,1);return x*x*(3-2*x);}
static void update(float dt){
 for(int i=0;i<2;i++){DeckUI *u=&decks[i];if(u->job&&SDL_AtomicGet(&u->job->done)){LoadJob *j=u->job;SDL_WaitThread(j->thread,NULL);u->job=NULL;if(j->result){int place=queue_find(j->path);if(place>=0)selection=place;u->next=j->result;library_load_track(u->next,&u->next_cue,u->next_hot);u->changing=1;auto_used[i]=0;auto_failures=0;u->autoplay=j->autoplay;u->time=0;audio_lock(&audio);audio_scratch_end(&audio.deck[i]);audio.deck[i].playing=0;gestures[i].source=0;audio_unlock(&audio);}else{message(j->error);if(automix&&auto_target==i){auto_target=-1;auto_used[i]=1;if(++auto_failures>=track_count){automix_stop();message("Automix fermato: nessun brano leggibile");}}}free(j);}
 if(u->changing){float old=u->time;u->time+=dt;if(old<1.7f&&u->time>=1.7f){library_store_deck(i);Track *incoming=u->next;track_free(audio_install(&audio,i,incoming));u->next=NULL;audio_lock(&audio);audio.deck[i].cue=u->next_cue;memcpy(audio.deck[i].hot,u->next_hot,sizeof(u->next_hot));audio_unlock(&audio);}
 if(u->time>=3.2f){u->changing=0;audio_lock(&audio);audio.deck[i].playing=u->autoplay;audio_unlock(&audio);message(u->autoplay?T("Brano in riproduzione"):automix?T("Automix: prossimo brano pronto"):T("Brano pronto: premi PLAY quando vuoi"));}}
 }
 if(picker_deck>=0){char p[4096];int state=picker_poll(p,sizeof(p));if(state){int i=picker_deck;picker_deck=-1;if(state==1)load(i,p);else if(state<0)message("Errore nel selettore file: trascina un brano o usa B");}}
 snapshot();
 if(automix){
  if(auto_target>=0){int target=auto_target,source=1-target;if(!view[target].track&&!decks[target].changing&&!decks[target].job){auto_target=-1;auto_fade_active=0;automix=0;message("Automix fermato: nessun brano pronto");}
   else if(view[target].track&&!decks[target].changing&&!decks[target].job){audio_lock(&audio);AudioDeck *src=&audio.deck[source],*dst=&audio.deck[target];double remaining=src->track&&src->pitch>0?fmax(0,(src->track->frames-src->position)/(DJ_RATE*src->pitch)):0;float bpm=src->track&&src->track->bpm>0?src->track->bpm*src->pitch:120;double phrase=16.*60./fmaxf(60,bpm);
    /* Tempi troppo lontani: niente voci rallentate, solo una dissolvenza piu' corta a velocita' naturale. */
    double multiple,ratio=tempo_ratio(dst,src,&multiple);int together=ratio>0&&fabs(ratio-1)<=.12;if(!together)phrase=fmin(phrase,6);
    if(!auto_fade_active&&remaining<=phrase){audio_seek(dst,dst->cue);if(!together||!align_deck(dst,src,.12))dst->pitch=1;dst->loop=0;dst->playing=1;auto_used[target]=1;automix_loading[target]=0;auto_to=target;auto_from=audio.cross;auto_duration=(float)fmax(.25,fmin(phrase,remaining));auto_elapsed=0;auto_fade_active=1;}
    if(auto_fade_active){auto_elapsed+=dt;float progress=ease(auto_elapsed/auto_duration);audio.cross=auto_from+(auto_to-auto_from)*progress;if(auto_elapsed>=auto_duration){src->playing=0;active=target;auto_used[source]=1;auto_target=-1;auto_fade_active=0;auto_return=target;auto_pitch=dst->pitch;}}
    audio_unlock(&audio);}}
  else{int src=mix_cross<=.5f?0:1;if(!view[src].playing&&view[1-src].playing)src=1-src;View *v=&view[src];float bpm=v->track&&v->track->bpm>0?v->track->bpm*v->pitch:120;double phrase=16.*60./fmaxf(60,bpm),lead=phrase+60.;/* un minuto di anticipo: sulla Vita un brano puo' metterci piu' di 15 secondi a caricarsi */double remaining=v->track&&v->pitch>0?fmax(0,(v->track->frames-v->position)/(DJ_RATE*v->pitch)):INFINITY;
   if(v->track&&v->playing&&!v->loop&&remaining<lead){int target=1-src;if((!view[target].track||auto_used[target])&&!decks[target].job&&!decks[target].changing&&track_count){int next=queue_next(v->track->path);selection=next;automix_loading[target]=1;load(target,tracks[next]);auto_used[target]=0;}
    /* Coda vuota: meglio lasciar finire il brano che rimettere quello appena suonato. */
    if((view[target].track&&!auto_used[target])||decks[target].job||decks[target].changing){auto_target=target;auto_elapsed=0;auto_fade_active=0;audio_lock(&audio);audio.deck[target].playing=0;audio_unlock(&audio);}}
  }
 }
 /* Finita la dissolvenza il brano torna pian piano alla sua velocita'; se il DJ tocca il pitch, comanda lui. */
 if(auto_return>=0&&!auto_fade_active){audio_lock(&audio);AudioDeck *d=&audio.deck[auto_return];if(!automix||d->pitch!=auto_pitch||d->pitch==1)auto_return=-1;else{float step=dt*.002f;d->pitch=fabsf(d->pitch-1)<=step?1:d->pitch+(d->pitch<1?step:-step);auto_pitch=d->pitch;}audio_unlock(&audio);}
 record_watch(dt);
 if(queue_dirty&&!browsing)queue_save();
 if(status_time>0)status_time-=dt;
}
static ArmPoint scale_arm_point(ArmPoint p,int i,float scale){float oldcx=124.f+661.f*i,cx,cy,size;platter_layout(i,&cx,&cy,&size);(void)size;float direction=i?-1.f:1.f;return (ArmPoint){cx+direction*(p.x-oldcx)*scale,cy+(p.y-234.f)*scale};}
static void arm(int i,float parked,float progress,float scale){
 Tonearm a=tonearm_geometry(i,parked,progress);if(scale!=1.f){a.pivot=scale_arm_point(a.pivot,i,scale);a.control1=scale_arm_point(a.control1,i,scale);a.control2=scale_arm_point(a.control2,i,scale);a.cartridge=scale_arm_point(a.cartridge,i,scale);a.needle=scale_arm_point(a.needle,i,scale);}SDL_Point path[25];
 for(int j=0;j<=24;j++){float t=j/24.f,u=1-t;path[j]=(SDL_Point){(int)(u*u*u*a.pivot.x+3*u*u*t*a.control1.x+3*u*t*t*a.control2.x+t*t*t*a.cartridge.x),(int)(u*u*u*a.pivot.y+3*u*u*t*a.control1.y+3*u*t*t*a.control2.y+t*t*t*a.cartridge.y)};}
 int stroke=(int)fmaxf(1,lrintf(3*scale)),shadow=(int)fmaxf(2,lrintf(4*scale));
 for(int k=-shadow;k<=shadow;k++){SDL_Point shifted[25];for(int j=0;j<=24;j++)shifted[j]=(SDL_Point){path[j].x+k,path[j].y+2};color(17,22,20,190);SDL_RenderDrawLines(renderer,shifted,25);}
 for(int k=-stroke;k<=stroke;k++){SDL_Point shifted[25];for(int j=0;j<=24;j++)shifted[j]=(SDL_Point){path[j].x+k,path[j].y};int shade=205-abs(k)*27;color(shade-12,shade,shade-3,255);SDL_RenderDrawLines(renderer,shifted,25);}
 int pin=(int)fmaxf(2,lrintf(5*scale));for(int k=-pin;k<=pin;k++){color(64+abs(k)*4,59+abs(k)*3,115+abs(k)*5,255);SDL_RenderDrawLine(renderer,a.cartridge.x+k,a.cartridge.y,a.needle.x+k,a.needle.y-2);}
 color(225,220,174,255);SDL_RenderDrawLine(renderer,a.needle.x,a.needle.y-3,a.needle.x,a.needle.y);
 int pr=(int)fmaxf(9,lrintf(22*scale)),inner=(int)fmaxf(5,lrintf(13*scale));for(int y=-pr;y<=pr;y++){int rx=(int)sqrtf((float)pr*pr-y*y);color(30,36,31,255);SDL_RenderDrawLine(renderer,a.pivot.x-rx,a.pivot.y+y,a.pivot.x+rx,a.pivot.y+y);}
 for(int y=-inner;y<=inner;y++){int rx=(int)sqrtf((float)inner*inner-y*y);color(149+y*2,164+y*2,151+y*2,255);SDL_RenderDrawLine(renderer,a.pivot.x-rx,a.pivot.y+y,a.pivot.x+rx,a.pivot.y+y);}
 color(64,87,79,255);int pivot_stem=(int)fmaxf(5,lrintf(15*scale));SDL_RenderDrawLine(renderer,a.pivot.x,a.pivot.y-pivot_stem,a.pivot.x,a.pivot.y+pivot_stem);
}

static void waveform(View *v,int x,int y,int w,int h,int scrolling){fill(x,y,w,h,10,17,23);if(!v->track){color(32,53,54,255);SDL_RenderDrawLine(renderer,x,y+h/2,x+w-1,y+h/2);for(int k=1;k<10;k++){int gx=x+k*w/10;color(19,31,33,255);SDL_RenderDrawLine(renderer,gx,y+2,gx,y+h-3);}}else{float progress=v->position/v->track->frames;
 for(int k=0;k<w;k++){int bin=scrolling?(int)(progress*DJ_WAVE)+(k-w/2)/3:k*DJ_WAVE/w;if(bin<0||bin>=DJ_WAVE)continue;float amp=v->track->wave[bin];int a=(int)(amp*(h/2-2));color(70,140+(int)(amp*100),165-(int)(amp*80),255);SDL_RenderDrawLine(renderer,x+k,y+h/2-a,x+k,y+h/2+a);}
 int play=scrolling?w/2:(int)(progress*w);color(242,199,102,255);SDL_RenderDrawLine(renderer,x+play,y,x+play,y+h-1);
 for(int j=0;j<8;j++)if(v->hot[j]>=0&&!scrolling){int hx=x+(int)(v->hot[j]/v->track->frames*w);color(233,115,186,255);SDL_RenderDrawLine(renderer,hx,y,hx,y+6);}
 if(v->loop&&!scrolling){color(70,255,160,255);int a=x+v->loop_start/v->track->frames*w,b=x+v->loop_end/v->track->frames*w;SDL_RenderDrawLine(renderer,a,y+h-2,b,y+h-2);}}color(119,145,132,255);SDL_Rect frame={x,y,w,h};SDL_RenderDrawRect(renderer,&frame);}
static void slider(int x,int y,int h,float value,const char *caption){
 color(105,114,104,160);for(int j=0;j<=10;j++){int k=j*h/10,w=j%5?14:18;SDL_RenderDrawLine(renderer,x-w,y+k,x-8,y+k);SDL_RenderDrawLine(renderer,x+8,y+k,x+w,y+k);}
 fill(x-5,y,10,h,18,23,20);int sy=y+(int)((1-clamp(value,0,1))*h);
 fill(x-18,sy-8,36,16,26,31,27);for(int k=-6;k<=6;k++){color(165-k*4,173-k*4,155-k*4,255);SDL_RenderDrawLine(renderer,x-16,sy+k,x+16,sy+k);}color(225,232,216,255);SDL_RenderDrawLine(renderer,x-15,sy,x+15,sy);
 if(caption)label(caption,(SDL_Rect){x-29,y+h+9,58,18},white,1);
}
static void dial(int x,int y,int radius,float value,const char *caption,int enabled){
 for(int k=-radius;k<=radius;k++){int rx=(int)sqrtf(radius*radius-k*k);int shade=73-k*2;color(shade,shade+8,shade-5,255);SDL_RenderDrawLine(renderer,x-rx,y+k,x+rx,y+k);}
 float angle=2.35619449f+clamp(value,0,1)*4.71238898f;color(enabled?187:101,enabled?227:115,enabled?192:102,255);SDL_RenderDrawLine(renderer,x,y,x+cosf(angle)*(radius-2),y+sinf(angle)*(radius-2));
 if(caption)text(caption,x-23,y-radius-18,white,1);
}
static void horizontal_fader(int x0,int x1,int y,float value,const char *caption){
 color(128,139,125,180);for(int j=0;j<=20;j++){int x=x0+j*(x1-x0)/20,w=j%5?12:18;SDL_RenderDrawLine(renderer,x,y-w,x,y-7);SDL_RenderDrawLine(renderer,x,y+7,x,y+w);}
 fill(x0,y-4,x1-x0,8,17,23,20);int x=x0+(int)(clamp(value,0,1)*(x1-x0));fill(x-9,y-23,18,46,26,31,27);for(int k=-6;k<=6;k++){color(169-k*4,179-k*4,155-k*4,255);SDL_RenderDrawLine(renderer,x+k,y-20,x+k,y+20);}if(caption)label(caption,(SDL_Rect){x0,y+23,x1-x0,20},white,1);
}
/* Filtro del deck: il segno sta al centro quando non fa niente. */
/* ---- L'elenco a schermo: i brani di una cartella oppure la coda. Uguale su PC e console, cambiano solo le misure. ---- */
typedef struct {SDL_Rect box,top,foot;int x,w,y,h,rows;} ListLayout;
static ListLayout list_layout(void){
 if(HANDHELD_ACTIVE)return (ListLayout){{83,48,794,444},{640,54,221,30},{99,448,762,36},99,762,116,32,10};
 return (ListLayout){{160,140,704,480},{640,148,204,26},{180,560,660,34},180,660,204,31,11};
}
static int list_count(void){return queue_view?track_count:browser_count;}
static int *list_place(void){return queue_view?&queue_sel:&browser_selection;}
static int list_first(int rows){int n=list_count()-rows,first=*list_place()-rows+2;if(first>n)first=n;return first<0?0:first;}
static void list_switch(void){queue_view=!queue_view;clear_asked=0;if(queue_view){queue_sel=queue_next(NULL);if(queue_sel<0)queue_sel=0;}}
static void list_back(void){if(queue_view)list_switch();else if(browser_root)browsing=0;else browser_parent();}
static void list_page(int by){int *n=list_place(),last=list_count()-1;*n+=by*9;if(*n>last)*n=last;if(*n<0)*n=0;}
/* I comandi in fondo, nell'ordine in cui sono disegnati. */
static void list_do(int k){
 if(k!=4)clear_asked=0;
 if(!queue_view){if(k==0)browser_activate(browser_selection);else if(k==1){if(browser_selection<browser_count&&!browser_entries[browser_selection].directory)queue_add(browser_entries[browser_selection].path);}else if(k==2)queue_add_folder();else list_back();return;}
 if(k==0){if(queue_sel<track_count){selection=queue_sel;load(active,tracks[queue_sel]);browsing=0;}}else if(k==1)queue_remove(queue_sel);else if(k==4)queue_clear();else queue_move(k==2?-1:1);
}
static void list_key(SDL_Keycode key){
 int *n=list_place();if(key!=SDLK_x)clear_asked=0;
 switch(key){case SDLK_UP:if(*n>0)--*n;break;case SDLK_DOWN:if(*n+1<list_count())++*n;break;
 case SDLK_RETURN:list_do(0);break;case SDLK_RIGHT:if(!queue_view)list_do(0);break;case SDLK_LEFT:case SDLK_BACKSPACE:list_back();break;
 case SDLK_q:list_do(1);break;case SDLK_DELETE:if(queue_view)list_do(1);break;case SDLK_x:list_do(queue_view?4:2);break;case SDLK_a:if(!queue_view)list_do(2);break;
 case SDLK_PAGEUP:if(queue_view)list_do(2);else list_page(-1);break;case SDLK_PAGEDOWN:if(queue_view)list_do(3);else list_page(1);break;
 case SDLK_l:case SDLK_c:list_switch();break;default:break;}
}
static void list_click(int x,int y){
 ListLayout l=list_layout();int n;if(!inside(l.box,x,y)){browsing=0;return;}
 if(inside(l.top,x,y)){list_switch();return;}
 if((n=cell_at(l.foot,queue_view?5:4,x,y))>=0){list_do(n);return;}
 if(y>=l.y&&y<l.y+l.rows*l.h&&x>=l.x&&x<l.x+l.w){n=list_first(l.rows)+(y-l.y)/l.h;if(n<list_count()){*list_place()=n;clear_asked=0;if(!queue_view)browser_activate(n);}}
 else if(!queue_view&&y<l.y)list_back();
}
static void list_draw(void){
 ListLayout l=list_layout();char s[1100];fill(l.box.x,l.box.y,l.box.w,l.box.h,7,13,16);color(68,226,157,255);SDL_RenderDrawRect(renderer,&l.box);
 int title=l.box.y+(HANDHELD_ACTIVE?11:15),under=l.y-(HANDHELD_ACTIVE?29:27),next=queue_next(view[active].playing&&view[active].track?view[active].track->path:NULL);
 if(queue_view){snprintf(s,sizeof(s),T("CODA - BRANI: %d"),track_count);text(s,l.x+4,title,green,0);}else text(active?T("SCEGLI IL BRANO - DECK B"):T("SCEGLI IL BRANO - DECK A"),l.x+4,title,green,0);
 clipped(queue_view?T("AUTO suona la coda, un disco dopo l'altro"):browser_root?T("MEMORIE DISPONIBILI"):browser_path,l.x+4,under,l.w-12,24,white,1);
 char other[64];if(queue_view)snprintf(other,sizeof(other),"%s %s",HANDHELD_ACTIVE?"\xe2\x96\xb3":"C",T("BRANI"));else snprintf(other,sizeof(other),T("%s CODA (%d)"),HANDHELD_ACTIVE?"\xe2\x96\xb3":"C",track_count);box_button(other,l.top,0,1);
 int first=list_first(l.rows),count=list_count(),here=*list_place();
 for(int j=first;j<count&&j<first+l.rows;j++){int y=l.y+(j-first)*l.h;if(j==here)fill(l.x,y,l.w-10,l.h-2,32,72,63);
  if(!queue_view){clipped(browser_entries[j].name,l.x+9,y+2,l.w-26,l.h-4,white,0);continue;}
  const char *name=strrchr(tracks[j],'/');snprintf(s,sizeof(s),"%d.",j+1);clipped(s,l.x+9,y+2,50,l.h-4,j==next?green:white,0);snprintf(s,sizeof(s),"%s%.1000s",j==next?"\xe2\x96\xb6 ":"",name?name+1:tracks[j]);char *dot=strrchr(s,'.');if(dot&&dot!=s)*dot=0;clipped(s,l.x+62,y+2,l.w-80,l.h-4,j==next?green:white,0);}
 if(queue_view&&!count)label(T("La coda e' vuota"),(SDL_Rect){l.x,l.y+l.h*4,l.w,l.h},white,0);
 if(count>l.rows){int whole=l.rows*l.h,tall=whole*l.rows/count;fill(l.x+l.w-5,l.y,5,whole,20,30,30);fill(l.x+l.w-5,l.y+(whole-tall)*first/(count-l.rows),5,tall,75,230,165);}
 /* Sulle console i tasti si mostrano coi loro simboli: corti, e uguali in tutte le lingue. */
 static const char *keys[2][2][5]={{{"\xe2\x9c\x95","\xe2\x96\xa1","START","\xe2\x97\x8b",""},{"\xe2\x9c\x95","\xe2\x96\xa1","L","R","START"}},{{"INVIO","Q","A","ESC",""},{"INVIO","CANC","PGUP","PGDN","X"}}};
 const char *what[2][5]={{browser_selection<browser_count&&!browser_entries[browser_selection].directory?T("CARICA"):T("APRI"),T("IN CODA"),T("TUTTI"),T("INDIETRO"),""},{T("CARICA"),T("TOGLI"),T("SU"),T("GIU'"),clear_asked&&SDL_GetTicks()-clear_asked<3000?T("SICURO?"):T("SVUOTA")}};
 for(int k=0;k<(queue_view?5:4);k++){snprintf(s,sizeof(s),KEYS_ONLY?"%s %s":"%s  %s",T(keys[!HANDHELD_ACTIVE][queue_view][k]),what[queue_view][k]);box_button(s,cell(l.foot,queue_view?5:4,k),k==4&&clear_asked&&SDL_GetTicks()-clear_asked<3000,1);}
}
/* Le guide, in italiano: le altre lingue sono in lang.c. */
static const char *const vita_help[]={"CROCE play/pausa   CERCHIO cue   QUADRATO sync   TRIANGOLO brano",
 "L deck A   R deck B   START apre e chiude i pad",
 "Croce direzionale: su/giu pitch, sinistra/destra salto di 4 battute",
 "CUE: da fermo fissa il punto, mentre suona ci torna",
 "SELECT + QUADRATO bassi, TRIANGOLO eco, CROCE loop, sx/dx lunghezza loop",
 "SELECT + tocco su un pad: cancella il cue o il campione",
 "Scratch: gira il disco col dito, o usa le due levette",
 "LIVE: loop, bassi, uscita con eco e filtro dei due deck",
 "GRID: corregge tempo e battute. KEY LOCK blocca la tonalita'",
 "Tocca la percentuale sotto il pitch per riportarlo a zero",
 "CUE A / CUE B, o SELECT + L/R: master a sinistra, cuffia a destra",
 "Controller PS4: L2/R2 filtro del deck, con SHARE crossfader",
 "Per casse e cuffie separate serve uno sdoppiatore stereo",
 "REC registra la serata in MP3, con la scaletta: data/vitadj/recordings"};
static const char *const psp_help[]={"FRECCE: scegli il comando   X: premi",
 "Fader e filtri: tieni X e muovi con le frecce",
 "START play/pausa   CERCHIO cue   QUADRATO sync   TRIANGOLO brano",
 "L: deck A   R: deck B",
 "R + sinistra/destra: crossfader   R + su/giu: volume",
 "L + sinistra/destra: filtro   L + su/giu: pitch",
 "SELECT + QUADRATO bassi, TRIANGOLO eco, X loop, sx/dx lunghezza",
 "SELECT + su/giu: salto di 4 battute   SELECT + START: apre i pad",
 "SELECT + X su un pad: cancella il cue o il campione",
 "SELECT + L/R: cuffia su A o B",
 "Levetta: scratch. Mentre scratchi, QUADRATO taglia il suono",
 "Solo MP3, nella cartella MUSIC della memory stick"};
static const char *const pc_help[]={"L / clic sul titolo: scegli il brano. B: elenco music/. V: cuffia.",
 "TAB: cambia deck. Spazio: play/pausa. S: stop e torna a zero.",
 "C / CUE: da fermo fissa il punto, mentre suona ci torna. SHIFT+C: fissa.",
 "1-8: pad. SHIFT+pad: cancella cue/campione; in PAD FX azzera effetti.",
 "M / intestazioni colorate: Hot Cue, Pad FX, Beat Jump, Sampler.",
 "O: loop a tempo, , e . lo dimezzano e raddoppiano. Frecce: salto 4 beat.",
 "Y / SYNC: tempo/fase. T: tap tempo. Ctrl+frecce: correggi beatgrid.",
 "SU/GIU: pitch +/-1%. Trascina pitch, volumi, EQ e crossfader.",
 "Waveform: cerca nel brano. Trascina i piatti (mouse/touch): SCRATCH.",
 "Levette analogiche: SX controlla A, DX controlla B; centro = rilascio.",
 "FX indipendenti A/B: delay, filtri, drive, crush, tremolo, flanger, reverb.",
 "R: registra la serata. A: automix. P: config. F: schermo intero.",
 "CUE A/B: master mono a sinistra, deck in cuffia mono a destra.",
 "K: bassi via. E: uscita con eco. N: tonalita' bloccata. Filtro: scheda LIVE.",
 "La registrazione salva il mix e la scaletta dei brani, senza il cue.",
 "Controller: L2/R2 filtro del deck attivo, con SELECT/SHARE crossfader."};
/* Chi l'ha fatto: la stessa pagina su PC e console, centrata nel riquadro. */
static void about_draw(SDL_Rect r){
 char s[96];int y=r.y+r.h/12;SDL_Rect line={r.x+20,y,r.w-40,40};
 label("VITA DJ",line,green,0);snprintf(s,sizeof(s),T("Versione %s"),DJ_VERSION);line.y+=40;line.h=28;label(s,line,white,1);
 line.y+=32;label(T("Console da DJ per PC, PS Vita e PSP"),line,white,1);
 line.y+=64;line.h=34;label(T("Realizzato da Stefano Basile"),line,white,0);
 line.y+=58;line.h=28;label(T("Scopri i nostri prodotti:"),line,white,1);line.y+=30;line.h=38;label("8byte.it",line,green,0);
 line.y+=46;line.h=26;
 /* La PSP non sa aprire i siti sicuri di oggi: dice solo dove trovare le versioni nuove. */
 if(KEYS_ONLY){label(T("Versioni nuove:"),line,white,1);line.y+=28;label("github.com/figarocool/vitadj",line,green,1);return;}
 char t[120],v[16];label(update_text(t,sizeof(t)),line,green,1);UpdateState now=update_state(v);
 snprintf(s,sizeof(s),T("%s  AGGIORNAMENTI AUTOMATICI: %s"),HANDHELD_ACTIVE?"\xe2\x96\xa1":"Y",update_auto?T("SI'"):T("NO"));box_button(s,update_auto_box(r),0,1);
 if(now==UPDATE_READY||now==UPDATE_AVAILABLE){snprintf(s,sizeof(s),"%s  %s",HANDHELD_ACTIVE?"\xe2\x9c\x95":T("INVIO"),now==UPDATE_READY?T("RIAVVIA ORA"):T("APRI LA PAGINA"));box_button(s,update_go_box(r),1,1);}
}
static void filter_bar(SDL_Rect r,float value,int i){
 int mid=r.x+r.w/2,half=r.w/2-4,x=mid+(int)(value*half);fill(r.x,r.y,r.w,r.h,16,24,26);if(x<mid)fill(x,r.y+2,mid-x,r.h-4,140,84,40);else fill(mid,r.y+2,x-mid,r.h-4,40,98,140);
 color(113,132,124,255);SDL_RenderDrawRect(renderer,&r);SDL_RenderDrawLine(renderer,mid,r.y+3,mid,r.y+r.h-4);label(r.w<100?"FILT":T("FILTRO"),(SDL_Rect){r.x+3,r.y+2,r.w/2-8,r.h-4},white,1);label(i?"B":"A",(SDL_Rect){mid+5,r.y+2,r.w/2-8,r.h-4},white,1);fill(x-3,r.y+1,6,r.h-2,225,232,216);
}
static void panel(int x,int y,int w,int h){fill(x,y,w,h,20,26,28);color(48,66,61,255);SDL_Rect r={x,y,w,h};SDL_RenderDrawRect(renderer,&r);}
static void draw_background(void){
 color(7,11,13,255);SDL_RenderClear(renderer);fill(8,6,1008,760,15,20,22);color(48,66,61,255);SDL_Rect shell={8,6,1008,760};SDL_RenderDrawRect(renderer,&shell);
 panel(12,90,340,524);panel(673,90,339,524);panel(356,90,313,524);panel(12,618,340,112);panel(673,618,339,112);panel(356,618,313,112);
}
static void meter(int x,int y,int h,float value){fill(x,y,5,h,10,17,15);int v=(int)(clamp(value,0,1)*h);for(int k=0;k<v;k++){float f=(float)k/h;color(f>.85f?232:f>.65f?222:72,f>.85f?84:f>.65f?190:208,f>.85f?74:f>.65f?82:113,255);SDL_RenderDrawLine(renderer,x,y+h-1-k,x+4,y+h-1-k);}}
static void draw_deck(int i,SDL_Texture *disc,float dt){
 DeckUI *u=&decks[i];View *v=&view[i];int dx=i*661,visible=v->track!=NULL;float offset=0,parked=v->track&&v->position>0?0:1,cx,cy,size;platter_layout(i,&cx,&cy,&size);
 if(u->changing){float a=u->time;parked=a<.6f?ease(a/.6f):a>2.5f?1-ease((a-2.5f)/.7f):1;if(a<.6f)visible=v->track!=NULL;else if(a<1.4f){visible=v->track!=NULL;offset=-440*ease((a-.6f)/.8f);}else if(a<1.7f)visible=0;else{visible=1;offset=-440*(1-ease((a-1.7f)/.8f));}}
 if(v->playing&&!v->scratching&&!u->changing){u->angle=fmodf(u->angle+200*v->pitch*dt,360);parked=0;}
 if(visible){int d=(int)size;SDL_Rect r={(int)cx-d/2,(int)(cy+offset)-d/2,d,d},clip={13,91,998,522};SDL_RenderSetClipRect(renderer,&clip);SDL_RenderCopyEx(renderer,disc,NULL,&r,u->angle,NULL,SDL_FLIP_NONE);draw_record_center(i,cx,cy+offset,size,u->angle);SDL_RenderSetClipRect(renderer,NULL);}
 if(v->scratching)parked=0;
 if(u->changing)u->parked=parked;else u->parked+=(parked-u->parked)*fminf(1,dt*8);
 arm(i,u->parked,v->track?(float)(v->position/v->track->frames):0,1);
 char s[300];fill(15+dx,94,333,30,12,17,48);int load_pct=deck_load_progress(i);if(load_pct==100)snprintf(s,sizeof(s),"%s",T("INSERIMENTO DISCO"));else if(load_pct>=0)snprintf(s,sizeof(s),T("CARICAMENTO %d%%"),load_pct);
 clipped(load_pct>=0?s:track_title(i,s,sizeof(s)),22+dx,99,318,22,white,0);if(load_pct>=0){fill(19+dx,120,325,3,8,15,15);fill(19+dx,120,325*load_pct/100,3,74,220,145);}
 if(i==active){color(83,214,170,255);SDL_Rect r={14+dx,93,335,32};SDL_RenderDrawRect(renderer,&r);}
 double seconds=v->position/DJ_RATE,duration=v->track?(double)v->track->frames/DJ_RATE:0;int n=snprintf(s,sizeof(s),"%02d:%02d / %02d:%02d    BPM ",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60);
 if(v->track&&v->track->bpm>0)snprintf(s+n,sizeof(s)-n,"%.1f",v->track->bpm*v->pitch);else snprintf(s+n,sizeof(s)-n,"--");text(s,17+dx,355,white,1);
 snprintf(s,sizeof(s),"%+.1f%%",(v->pitch-1)*100);label(s,pc_percent(i),v->pitch==1?white:green,1);waveform(v,15+dx,378,333,20,0);
 const char *names[5]={"CUE","STOP",v->playing?"PAUSE":"PLAY","SYNC",s};loop_name(i,s,sizeof(s));
 for(int b=0;b<5;b++)box_button(names[b],cell(pc_transport(i),5,b),b==0?v->cue>0:b==2?v->playing:b==4?v->loop:0,1);
 static const char *modes[]={"HOT CUE","PAD FX","JUMP","SAMPLER"};for(int m=0;m<4;m++)box_button(modes[m],cell(pc_modes(i),4,m),v->pad_mode==m,1);
 for(int k=0;k<8;k++){char name[24];int on=pad_state(i,k,name,sizeof(name));const int *c=pad_colors[k%4];tinted_button(name,cell(pc_pads(i,k/4),4,k%4),on,c[0],c[1],c[2],1);}
 slider(323+dx,PC_PITCH_Y,PC_PITCH_H,clamp((v->pitch-.8f)/.4f,0,1),NULL);
 int mx=i?642:382;label("GAIN",(SDL_Rect){mx-25,92,50,15},white,1);dial(mx,119,11,v->gain/2,NULL,1);snprintf(s,sizeof(s),"%.1f",v->gain);label(s,(SDL_Rect){mx-20,132,40,16},white,1);
 slider(mx,PC_VOL_Y,PC_VOL_H,v->volume,i?"VOL B":"VOL A");meter(i?612:407,PC_VOL_Y,PC_VOL_H,v->peak);
 label(i?"EQ B":"EQ A",(SDL_Rect){pc_eq_x[i][0],350,84,18},i==active?green:white,1);static const char *bands[]={"LOW","MID","HIGH"};for(int j=0;j<3;j++)slider(pc_eq_x[i][j],PC_EQ_Y,PC_EQ_H,v->eq[j]/2,bands[j]);
 button(i?"B FX":"A FX",15+dx,626,50,24,v->fx_enabled);button("RESET",288+dx,626,60,24,0);
 fill(73+dx,631,206,14,16,25,22);fill(73+dx,631,(int)(206*v->wet),14,48,112,89);snprintf(s,sizeof(s),"DRY / WET  %.0f%%",v->wet*100);label(s,(SDL_Rect){73+dx,630,206,16},white,1);
 for(int k=0;k<8;k++)box_button(fx_names[k],cell(pc_effects(i,k/4),4,k%4),v->fx_enabled&&v->effects[k],1);
}
static void draw_vita_arm(int i,float cx,float cy,float diameter,float progress,float deployed){
 float side=i?-1.f:1.f,r=diameter*.5f;
 float px=cx+side*r*1.10f,py=cy-r*.28f;
 progress=clamp(progress,0,1);deployed=ease(deployed);
 float park_x=cx+side*r*1.13f,park_y=cy+r*.55f;
 float groove_x=cx+side*r*(.72f-.32f*progress),groove_y=cy+r*(.45f-.22f*progress);
 float nx=park_x+(groove_x-park_x)*deployed,ny=park_y+(groove_y-park_y)*deployed;
 float dx=nx-px,dy=ny-py,length=sqrtf(dx*dx+dy*dy);if(length<1)length=1;
 float ux=dx/length,uy=dy/length,perp_x=-uy,perp_y=ux;
 float hx=nx-ux*11.f,hy=ny-uy*11.f;
 color(3,7,8,210);SDL_RenderDrawLine(renderer,(int)px+2,(int)py+3,(int)hx+2,(int)hy+3);
 color(76,91,84,255);SDL_RenderDrawLine(renderer,(int)px+1,(int)py+1,(int)hx+1,(int)hy+1);
 color(206,213,198,255);SDL_RenderDrawLine(renderer,(int)px,(int)py,(int)hx,(int)hy);
 color(115,128,119,255);SDL_RenderDrawLine(renderer,(int)px-1,(int)py-1,(int)hx-1,(int)hy-1);
 float wx=px-ux*13.f,wy=py-uy*13.f;
 color(73,82,77,255);SDL_RenderDrawLine(renderer,(int)(wx-perp_x*5),(int)(wy-perp_y*5),(int)(wx+perp_x*5),(int)(wy+perp_y*5));
 color(160,171,158,255);SDL_RenderDrawLine(renderer,(int)(wx-perp_x*3),(int)(wy-perp_y*3),(int)(wx+perp_x*3),(int)(wy+perp_y*3));
 color(65,75,69,255);SDL_RenderDrawLine(renderer,(int)px-10,(int)py,(int)px+10,(int)py);
 color(154,171,158,255);for(int y=-5;y<=5;y++){int w=(int)sqrtf((float)(25-y*y));SDL_RenderDrawLine(renderer,(int)px-w,(int)py+y,(int)px+w,(int)py+y);}
 SDL_Point head[5]={{(int)(hx-ux*5+perp_x*4),(int)(hy-uy*5+perp_y*4)},{(int)(hx+ux*6+perp_x*4),(int)(hy+uy*6+perp_y*4)},{(int)(hx+ux*6-perp_x*4),(int)(hy+uy*6-perp_y*4)},{(int)(hx-ux*5-perp_x*4),(int)(hy-uy*5-perp_y*4)},{(int)(hx-ux*5+perp_x*4),(int)(hy-uy*5+perp_y*4)}};
 color(187,198,182,255);SDL_RenderDrawLines(renderer,head,5);
 color(119,103,223,255);SDL_RenderDrawLine(renderer,(int)(hx+ux*5),(int)(hy+uy*5),(int)nx,(int)(ny+3));
}
static void draw_vita_deck(int i,SDL_Texture *disc,float dt){
 View *v=&view[i];DeckUI *u=&decks[i];float cx,cy,d;vita_layout(i,&cx,&cy,&d);float radius=d*.5f;
 SDL_Rect plate={(int)(cx-radius-7),(int)(cy-radius-7),(int)d+14,(int)d+14};SDL_RenderCopy(renderer,platter_base_texture,NULL,&plate);
 SDL_Rect vinyl={(int)(cx-radius),(int)(cy-radius),(int)d,(int)d};SDL_RenderCopyEx(renderer,disc,NULL,&vinyl,u->angle,NULL,SDL_FLIP_NONE);draw_record_center(i,cx,cy,d,u->angle);
 if(v->playing&&!v->scratching&&!u->changing)u->angle=fmodf(u->angle+200*v->pitch*dt,360.f);
 float arm_target=v->track&&!u->changing&&(v->playing||v->position>0||v->scratching);float step=fminf(1.f,dt*2.5f);u->arm_deploy=arm_target?fminf(1.f,u->arm_deploy+step):fmaxf(0.f,u->arm_deploy-step);
 draw_vita_arm(i,cx,cy,d,v->track?(float)(v->position/v->track->frames):0,u->arm_deploy);
 char s[300];SDL_Rect title=v_title(i);fill(title.x,title.y,title.w,title.h,12,17,40);int load_pct=deck_load_progress(i);if(load_pct==100)snprintf(s,sizeof(s),"%s",T("INSERIMENTO DISCO"));else if(load_pct>=0)snprintf(s,sizeof(s),T("CARICAMENTO %d%%"),load_pct);
 clipped(load_pct>=0?s:track_title(i,s,sizeof(s)),title.x+8,title.y+1,title.w-16,27,white,0);if(load_pct>=0){fill(title.x+8,title.y+25,title.w-16,3,7,12,13);fill(title.x+8,title.y+25,(title.w-16)*load_pct/100,3,70,221,143);}if(active==i){color(90,239,170,255);SDL_RenderDrawRect(renderer,&title);}
 double seconds=v->position/DJ_RATE,duration=v->track?(double)v->track->frames/DJ_RATE:0;SDL_Rect wave=v_wave(i);
 snprintf(s,sizeof(s),"%02d:%02d / %02d:%02d",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60);text(s,wave.x+(expanded?50:0),wave.y-22,white,1);
 if(v->track&&v->track->bpm>0)snprintf(s,sizeof(s),"BPM %.1f",v->track->bpm*v->pitch);else snprintf(s,sizeof(s),"BPM --");text(s,wave.x+(expanded?186:200),wave.y-22,green,1);
 waveform(v,wave.x,wave.y,wave.w,wave.h,0);
 slider(v_pitch_x(i),v_pitch_y(),v_pitch_h(),clamp((v->pitch-.8f)/.4f,0,1),NULL);snprintf(s,sizeof(s),"%+.1f%%",(v->pitch-1)*100);label(s,v_percent(i),v->pitch==1?white:green,1);
 char loop_text[24];const char *names[5]={"CUE","STOP",v->playing?"PAUSE":"PLAY","SYNC",loop_name(i,loop_text,sizeof(loop_text))};if(KEYS_ONLY&&!strncmp(loop_text,"LOOP ",5)){memmove(loop_text+3,loop_text+5,strlen(loop_text+5)+1);memcpy(loop_text,"LP ",3);}for(int b=0;b<5;b++)box_button(names[b],cell(v_transport(i),5,b),b==0?v->cue>0:b==2?v->playing:b==4?v->loop:0,1);
 if(expanded){static const char *modes[4]={"HOT CUE","FX","JUMP","SAMPLE"};for(int m=0;m<4;m++)box_button(modes[m],cell(v_modes(i),4,m),v->pad_mode==m,1);for(int k=0;k<8;k++){char name[24];int on=pad_state(i,k,name,sizeof(name));const int *c=pad_colors[k%4];tinted_button(name,cell(v_pads(i,k/4),4,k%4),on,c[0],c[1],c[2],1);}}
}
static void vita_row(int y,const char *name,float value,const char *shown){value=clamp(value,0,1);text(name,344,y,white,1);fill(V_BAR_X,y+8,V_BAR_W,6,8,14,15);fill(V_BAR_X,y+8,(int)(V_BAR_W*value),6,61,171,119);fill(V_BAR_X-3+(int)(V_BAR_W*value),y+2,6,18,208,224,207);label(shown,(SDL_Rect){V_BAR_X+V_BAR_W+6,y,48,22},white,1);}
static void frame_panel(int x,int y,int w,int h,int r,int g,int b){fill(x,y,w,h,r,g,b);color(54,74,68,255);SDL_Rect f={x,y,w,h};SDL_RenderDrawRect(renderer,&f);}
static void focus_draw(void);
static void render_vita(SDL_Texture **discs,float dt){
 /* Il disegno e' sempre 960x544: sulla PSP viene rimpicciolito a tutto schermo. */
 int out_w=960,out_h=544;SDL_GetRendererOutputSize(renderer,&out_w,&out_h);SDL_RenderSetViewport(renderer,NULL);SDL_RenderSetScale(renderer,out_w/960.f,out_h/544.f);color(7,11,13,255);SDL_RenderClear(renderer);
 frame_panel(6,4,948,536,15,21,22);frame_panel(8,37,318,V_BOTTOM-37,18,25,26);frame_panel(634,37,318,V_BOTTOM-37,18,25,26);frame_panel(328,37,304,V_BOTTOM-37,21,28,29);
 waveform(&view[0],8,7,468,28,1);waveform(&view[1],484,7,468,28,1);
 draw_vita_deck(0,discs[0],dt);draw_vita_deck(1,discs[1],dt);
 char s[96];View *v=&view[active];if(v->track&&v->track->bpm>0)snprintf(s,sizeof(s),"DECK %c   %.1f BPM   TAP",active?'B':'A',v->track->bpm*v->pitch);else snprintf(s,sizeof(s),"DECK %c   TAP BPM",active?'B':'A');label(s,v_center(41,24),green,1);
 const char *top[]={"REC","AUTO","CUE A","CUE B"},*tabs[]={"LIVE","FX","MIX","GRID",KEYS_ONLY?T("CUF"):T("CUFFIA")};int on[]={recording.on,automix,audio.split_cue&&audio.cue_deck==0,audio.split_cue&&audio.cue_deck==1};
 for(int k=0;k<4;k++){box_button(top[k],cell(v_center(68,30),4,k),on[k],1);}
 for(int k=0;k<5;k++)box_button(tabs[k],cell(v_center(102,30),5,k),panel_mode==k,1);
 fill(338,136,284,98,13,19,20);
 if(panel_mode==0){char name[24];box_button("/2",cell(v_live(0),3,0),0,1);box_button(loop_name(active,name,sizeof(name)),cell(v_live(0),3,1),v->loop,1);box_button("x2",cell(v_live(0),3,2),0,1);
  const char *quick[]={KEYS_ONLY?"BAS A":T("BASSI A"),KEYS_ONLY?"ECO A":"ECHO A",KEYS_ONLY?"ECO B":"ECHO B",KEYS_ONLY?"BAS B":T("BASSI B")};int lit[]={!view[0].kill,view[0].echo,view[1].echo,!view[1].kill};for(int k=0;k<4;k++)box_button(quick[k],cell(v_live(1),4,k),lit[k],1);for(int k=0;k<2;k++)filter_bar(cell(v_live(2),2,k),view[k].sweep,k);}
 else if(panel_mode==1){for(int k=0;k<2;k++)box_button(k?"DECK B":"DECK A",cell(v_center(139,24),2,k),active==k,1);snprintf(s,sizeof(s),"%.0f%%",v->feedback*100);vita_row(165,"FEEDB.",v->feedback/.8f,s);snprintf(s,sizeof(s),"%.0fms",v->delay_seconds*1000);vita_row(187,T("TEMPO"),(v->delay_seconds-.04f)/.91f,s);snprintf(s,sizeof(s),"%+.0f%%",v->filter*100);vita_row(209,T("TAGLIO"),(v->filter+1)/2,s);}
 else if(panel_mode==2){snprintf(s,sizeof(s),"%.1f",v->gain);vita_row(140,"GAIN",v->gain/2,s);snprintf(s,sizeof(s),"%.0f%%",v->wet*100);vita_row(171,"WET",v->wet,s);snprintf(s,sizeof(s),"%.0f%%",mix_master*100);vita_row(202,"MASTER",mix_master,s);}
 else if(panel_mode==3){static const char *tools[]={"BPM -","BPM +","GRID -","GRID +"};for(int k=0;k<4;k++)box_button(tools[k],cell(v_center(140,43),4,k),0,1);for(int k=0;k<2;k++)box_button(k?"KEY LOCK B":"KEY LOCK A",cell(v_center(186,43),2,k),view[k].keylock,1);}
 else{snprintf(s,sizeof(s),"%.0f%%",audio.cue_volume*100);vita_row(148,T("CUFFIA"),audio.cue_volume,s);snprintf(s,sizeof(s),"%.0f%%",audio.cue_mix*100);vita_row(190,"MASTER",audio.cue_mix,s);}
 static const char *names[2][5]={{"VOL A","LOW A","MID A","HIGH A","VOL B"},{"VOL A","LOW B","MID B","HIGH B","VOL B"}},*shorts[2]={"HI A","HI B"};float values[5]={view[0].volume,v->eq[0]/2,v->eq[1]/2,v->eq[2]/2,view[1].volume};
 for(int k=0;k<5;k++)slider(v_fader_x[k],V_EQ_Y,V_EQ_H,values[k],KEYS_ONLY&&k==3?shorts[active]:names[active][k]);
 meter(388,V_EQ_Y,V_EQ_H,view[0].peak);meter(567,V_EQ_Y,V_EQ_H,view[1].peak);
 horizontal_fader(V_CROSS_X0,V_CROSS_X1,V_CROSS_Y,mix_cross,NULL);label("A",(SDL_Rect){336,V_CROSS_Y-13,20,26},mix_cross<.5f?green:white,0);label("B",(SDL_Rect){604,V_CROSS_Y-13,20,26},mix_cross>.5f?green:white,0);label("CROSSFADER",(SDL_Rect){400,416,160,18},white,1);
 box_button(expanded?T("CHIUDI PAD"):T("APRI PAD"),v_bottom(0),expanded,0);snprintf(s,sizeof(s),T("CAMBIA DECK: %c"),active?'B':'A');box_button(s,v_bottom(1),0,0);box_button(T("SCEGLI BRANO"),v_bottom(2),browsing,0);
 char rec[160];label(status_time>0?status:recording.on?record_text(rec,sizeof(rec)):KEYS_ONLY?T("START play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano"):T("CROCE play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano"),(SDL_Rect){12,488,936,24},status_time<=0&&recording.on?(SDL_Color){255,96,84,255}:green,1);label(KEYS_ONLY?T("FRECCE scegli   X premi   L+frecce filtro/pitch   R+frecce cross/volume   SELECT aiuto"):T("L deck A   R deck B   START apre i pad   SELECT aiuto   SELECT + tasto: altri comandi"),(SDL_Rect){12,512,936,24},white,1);
 focus_draw();
 if(browsing)list_draw();
 if(help||config){fill(76,48,808,444,7,13,16);SDL_Rect box={76,48,808,444};color(75,230,165,255);SDL_RenderDrawRect(renderer,&box);text(help==2?"VITA DJ":T("VITA DJ - COMANDI"),98,62,green,0);if(help)box_button(help==2?T("△ COMANDI"):"\xe2\x96\xb3 ABOUT",ABOUT_VITA,0,1);char language[120];snprintf(language,sizeof(language),T("LINGUA: %s"),lang_label());fill(490,56,384,34,20,44,40);label(language,(SDL_Rect){520,60,324,26},green,1);label("<",(SDL_Rect){494,60,24,26},white,0);label(">",(SDL_Rect){846,60,24,26},white,0);if(help==2)about_draw((SDL_Rect){76,92,808,400});else if(KEYS_ONLY)for(int k=0;k<12;k++)label_left(T(psp_help[k]),(SDL_Rect){100,98+k*32,770,28});else for(int k=0;k<14;k++)label_left(T(vita_help[k]),(SDL_Rect){100,94+k*28,770,24});}
 SDL_RenderPresent(renderer);
}
static void drag_control_vita(int kind,int x,int y){
 float bar=clamp((x-V_BAR_X)/(float)V_BAR_W,0,1),fader=clamp((V_EQ_Y+V_EQ_H-y)/(float)V_EQ_H,0,1);
 audio_lock(&audio);switch(kind){case 0:audio.cross=clamp((x-V_CROSS_X0)/(float)(V_CROSS_X1-V_CROSS_X0),0,1);stop_automix_by_hand();break;
 case 2:case 3:audio.deck[kind-2].pitch=clamp(1.2f-(y-v_pitch_y())/(float)v_pitch_h()*.4f,.8f,1.2f);break;
 case 4:case 5:audio.deck[kind-4].volume=fader;break;case 6:case 7:case 8:audio.deck[active].eq[kind-6]=fader*2;break;
 case 16:audio.deck[active].feedback=bar*.8f;break;case 17:audio.deck[active].delay_seconds=bar*.91f+.04f;break;case 18:audio.deck[active].filter=bar*2-1;break;
 case 19:audio.deck[active].gain=bar*2;break;case 21:audio.deck[active].wet=bar;break;case 22:audio.master=bar;break;case 23:audio.cue_volume=bar;break;case 24:audio.cue_mix=bar;break;
 case 40:case 41:{SDL_Rect r=cell(v_live(2),2,kind-40);float v=clamp((x-r.x-4)/(float)(r.w-8),0,1)*2-1;audio.deck[kind-40].sweep=fabsf(v)<.08f?0:v;break;}default:break;}audio_unlock(&audio);
}
static void begin_drag_vita(int kind,int x,int y){drag=kind;drag_control_vita(kind,x,y);}
static void click_vita(int x,int y,int shifted){
 int n;
 if((help||config)&&x>=490&&x<=884&&y>=48&&y<92){language_step(1);return;}
 if(help==2&&about_click((SDL_Rect){76,92,808,400},x,y))return;
 if(help&&inside(ABOUT_VITA,x,y)){help=help==2?1:2;return;}
 if(help||config){help=config=0;return;}
 if(browsing){list_click(x,y);return;}
 for(int i=0;i<2;i++){
  if(y>=4&&y<37&&(x<480)==(i==0)){seek_fraction(i,(x-(i?484:8))/468.f);return;}
  if(inside(v_title(i),x,y)){active=i;choose_file();return;}
  if(inside(v_percent(i),x,y)){natural_pitch(i);return;}
  if(abs(x-v_pitch_x(i))<24&&y>=v_pitch_y()-10&&y<=v_pitch_y()+v_pitch_h()+8){active=i;begin_drag_vita(2+i,x,y);return;}
  if((n=cell_at(v_transport(i),5,x,y))>=0){press_transport(i,n,shifted);return;}
  SDL_Rect wave=v_wave(i);if(inside(wave,x,y)){seek_fraction(i,(x-wave.x)/(float)wave.w);return;}
  if(!expanded)continue;
  if((n=cell_at(v_modes(i),4,x,y))>=0){active=i;audio_lock(&audio);audio.deck[i].pad_mode=n;audio_unlock(&audio);return;}
  for(int row=0;row<2;row++)if((n=cell_at(v_pads(i,row),4,x,y))>=0){active=i;pad(n+row*4,shifted);return;}
 }
 if(inside(v_center(41,24),x,y)){tap_tempo();return;}
 if((n=cell_at(v_center(68,30),4,x,y))>=0){if(n==0)record_toggle();else if(n==1)automix_toggle();else cue_monitor(n-2);return;}
 if((n=cell_at(v_center(102,30),5,x,y))>=0){panel_mode=n;return;}
 if(inside((SDL_Rect){338,136,284,98},x,y)){
  if(panel_mode==0){if((n=cell_at(v_live(0),3,x,y))>=0){if(n==1)loop_toggle();else loop_scale(n?2:.5f);}else if((n=cell_at(v_live(1),4,x,y))>=0){if(n==0||n==3)kill_toggle(n/3);else echo_exit(n-1);}else if((n=cell_at(v_live(2),2,x,y))>=0)begin_drag_vita(40+n,x,y);}
  else if(panel_mode==3){if((n=cell_at(v_center(140,43),4,x,y))>=0){if(n<2)grid_adjust(n?.1f:-.1f,0);else grid_adjust(0,n==2?-1:1);}else if((n=cell_at(v_center(186,43),2,x,y))>=0)keylock_toggle(n);}
  else if(panel_mode==1){if((n=cell_at(v_center(139,24),2,x,y))>=0)active=n;else if(y>=164)begin_drag_vita(y<187?16:y<209?17:18,x,y);}
  else if(panel_mode==2)begin_drag_vita(y<167?19:y<198?21:22,x,y);
  else if(panel_mode==4)begin_drag_vita(y<180?23:24,x,y);
  return;
 }
 if(y>=V_EQ_Y-10&&y<=V_EQ_Y+V_EQ_H+10)for(int k=0;k<5;k++)if(abs(x-v_fader_x[k])<28){if(k==0)active=0;else if(k==4)active=1;begin_drag_vita(k==0?4:k==4?5:5+k,x,y);return;}
 if(y>=V_CROSS_Y-25&&y<=V_CROSS_Y+25&&x>=V_CROSS_X0-16&&x<=V_CROSS_X1+16){begin_drag_vita(0,x,y);return;}
 if(inside(v_bottom(0),x,y))expanded=!expanded;else if(inside(v_bottom(1),x,y))active=1-active;else if(inside(v_bottom(2),x,y))browser_open();
}
static void render(SDL_Texture **discs,float dt){
 if(HANDHELD_ACTIVE){render_vita(discs,dt);return;}
 draw_background();
 for(int i=0;i<2;i++)draw_platter_base(i);

 waveform(&view[0],12,12,496,72,1);waveform(&view[1],516,12,496,72,1);
 draw_deck(0,discs[0],dt);draw_deck(1,discs[1],dt);
 char s[80];label("VITA DJ",(SDL_Rect){428,104,168,34},white,0);
 const char *tabs[]={"LIVE","FX","GRID",T("CUFF")};for(int k=0;k<4;k++)box_button(tabs[k],cell(pc_tabs(),4,k),panel_mode==k,1);
 fill(424,194,176,132,14,20,21);
 if(panel_mode==0){char name[24];box_button("/2",cell(pc_tool(0),3,0),0,1);box_button(loop_name(active,name,sizeof(name)),cell(pc_tool(0),3,1),view[active].loop,1);box_button("x2",cell(pc_tool(0),3,2),0,1);
  for(int k=0;k<2;k++){box_button(k?T("BASSI B"):T("BASSI A"),cell(pc_tool(1),2,k),!view[k].kill,1);box_button(k?"ECHO B":"ECHO A",cell(pc_tool(2),2,k),view[k].echo,1);filter_bar(cell(pc_tool(3),2,k),view[k].sweep,k);}}
 else if(panel_mode==1){for(int k=0;k<2;k++)box_button(k?"DECK B":"DECK A",cell(pc_tool(0),2,k),active==k,1);snprintf(s,sizeof(s),"FEEDBACK %.0f%%",view[active].feedback*100);pc_param(232,s,view[active].feedback/.8f);snprintf(s,sizeof(s),"DELAY %.0f ms",view[active].delay_seconds*1000);pc_param(264,s,(view[active].delay_seconds-.04f)/.91f);snprintf(s,sizeof(s),T("TAGLIO PASS %+.0f%%"),view[active].filter*100);pc_param(296,s,(view[active].filter+1)/2);}
 else if(panel_mode==2){static const char *tools[2][2]={{"BPM -","BPM +"},{"GRID -","GRID +"}};for(int k=0;k<2;k++){for(int row=0;row<2;row++)box_button(tools[row][k],cell(pc_tool(row),2,k),0,1);box_button(k?"KEY LOCK B":"KEY LOCK A",cell(pc_tool(2),2,k),view[k].keylock,1);}box_button("TAP TEMPO",pc_tool(3),0,1);}
 else{snprintf(s,sizeof(s),T("VOLUME CUFFIA %.0f%%"),audio.cue_volume*100);pc_param(232,s,audio.cue_volume);snprintf(s,sizeof(s),"CUE / MASTER %.0f%%",audio.cue_mix*100);pc_param(264,s,audio.cue_mix);label(T("CUFFIA A / B in basso"),(SDL_Rect){428,300,168,18},white,1);}
 label("MASTER",(SDL_Rect){482,350,60,18},white,1);slider(512,PC_EQ_Y,PC_EQ_H,mix_master,NULL);meter(487,PC_EQ_Y,PC_EQ_H,mix_peak);meter(533,PC_EQ_Y,PC_EQ_H,mix_peak);snprintf(s,sizeof(s),"%.0f%%",mix_master*100);label(s,(SDL_Rect){490,PC_EQ_Y+PC_EQ_H+9,44,18},white,1);
 horizontal_fader(PC_CROSS_X0,PC_CROSS_X1,PC_CROSS_Y,mix_cross,"CROSSFADER");label("A",(SDL_Rect){362,PC_CROSS_Y-12,20,24},mix_cross<.5f?green:white,0);label("B",(SDL_Rect){642,PC_CROSS_Y-12,20,24},mix_cross>.5f?green:white,0);
 static const char *bar[]={"BRANO / L","REC / R","AUTOMIX / A","CUFFIA A","CUFFIA B","CONFIG / P","AIUTO / F1"};int on[]={picker_deck>=0,recording.on,automix,audio.split_cue&&audio.cue_deck==0,audio.split_cue&&audio.cue_deck==1,config,help};for(int k=0;k<7;k++)box_button(T(bar[k]),cell(pc_bar(),7,k),on[k],1);
 snprintf(s,sizeof(s),T("DECK %c ATTIVO"),active?'B':'A');label(s,(SDL_Rect){362,624,301,22},green,0);label(status_time>0?status:recording.on?record_text(s,sizeof(s)):automix?T("Automix attivo"):T("Pronto"),(SDL_Rect){362,654,301,20},status_time<=0&&recording.on?(SDL_Color){255,96,84,255}:white,1);label(T("TAB deck   SPAZIO play   C cue   Y sync"),(SDL_Rect){362,680,301,18},white,1);label(T("F1 tutti i comandi"),(SDL_Rect){362,702,301,18},white,1);

 if(browsing)list_draw();
 if(config){fill(170,155,684,463,10,20,23);text(T("CONFIGURAZIONE PC"),195,179,green,0);char s[160];snprintf(s,sizeof(s),T("Audio: %s - stereo %d Hz - PCM float"),SDL_GetCurrentAudioDriver()?SDL_GetCurrentAudioDriver():T("non disponibile"),DJ_RATE);text(s,195,217,white,1);button(T("SCHERMO INTERO / F"),195,275,625,33,0);button(recording.on?T("FERMA E SALVA REGISTRAZIONE"):T("REGISTRA LA SERATA"),195,325,625,33,recording.on);button(T("SALVA VOLUMI, EQ E CROSSFADER"),195,375,625,33,0);button(T("RIPRISTINA MIXER"),195,425,625,33,0);text(T("Uscita audio: dispositivo predefinito del sistema."),195,530,white,1);char language[120];snprintf(language,sizeof(language),T("LINGUA: %s"),lang_label());button(language,195,475,625,33,0);text(T("Clic fuori dal pannello o ESC per chiudere."),195,570,white,1);}
 if(help){fill(100,112,824,545,9,18,23);text(help==2?"VITA DJ":T("VITA DJ - COMANDI PC"),122,129,green,0);box_button(help==2?T("I  COMANDI"):"I  ABOUT",ABOUT_PC,0,1);if(help==2)about_draw((SDL_Rect){100,152,824,505});else for(int i=0;i<16;i++)text(T(pc_help[i]),122,173+i*29,white,1);}
 SDL_RenderPresent(renderer);
}
/* ---- PSP: non c'e' il touch. Un comando e' sempre evidenziato: le frecce passano al vicino, X lo preme.
   Su fader e filtri si tiene X e si muovono con le frecce. L e R tenuti danno accesso diretto
   a filtro, pitch, crossfader e volume senza spostare la selezione. ---- */
typedef struct {SDL_Rect r;int kind;} Spot; /* kind: lo stesso numero di drag_control_vita, -1 per un tasto */
enum {KEY_X=1,KEY_L=2,KEY_R=4};
static int focus_x=167,focus_y=400,keys_held,keys_used,arrow_x,arrow_y,arrow_stop;static float arrow_time;
static int spots(Spot *s){
 int n=0;
#define SPOT(rect,k) (s[n].r=(rect),s[n++].kind=(k))
 for(int i=0;i<2;i++){
  SPOT(v_title(i),-1);SPOT(((SDL_Rect){v_pitch_x(i)-20,v_pitch_y()-8,40,v_pitch_h()+16}),2+i);
  for(int k=0;k<5;k++)SPOT(cell(v_transport(i),5,k),-1);
  if(expanded){for(int k=0;k<4;k++)SPOT(cell(v_modes(i),4,k),-1);for(int k=0;k<8;k++)SPOT(cell(v_pads(i,k/4),4,k%4),-1);}
 }
 SPOT(v_center(41,24),-1);for(int k=0;k<4;k++)SPOT(cell(v_center(68,30),4,k),-1);for(int k=0;k<5;k++)SPOT(cell(v_center(102,30),5,k),-1);
 if(panel_mode==0){for(int k=0;k<3;k++)SPOT(cell(v_live(0),3,k),-1);for(int k=0;k<4;k++)SPOT(cell(v_live(1),4,k),-1);for(int k=0;k<2;k++)SPOT(cell(v_live(2),2,k),40+k);}
 else if(panel_mode==1){for(int k=0;k<2;k++)SPOT(cell(v_center(139,24),2,k),-1);for(int k=0;k<3;k++)SPOT(v_center(165+k*22,21),16+k);}
 else if(panel_mode==2){static const int kinds[3]={19,21,22};for(int k=0;k<3;k++)SPOT(v_center(140+k*31,26),kinds[k]);}
 else if(panel_mode==3){for(int k=0;k<4;k++)SPOT(cell(v_center(140,43),4,k),-1);for(int k=0;k<2;k++)SPOT(cell(v_center(186,43),2,k),-1);}
 else for(int k=0;k<2;k++)SPOT(v_center(146+k*42,30),23+k);
 static const int fader[5]={4,6,7,8,5};for(int k=0;k<5;k++)SPOT(((SDL_Rect){v_fader_x[k]-22,V_EQ_Y-8,44,V_EQ_H+16}),fader[k]);
 SPOT(((SDL_Rect){V_CROSS_X0-10,V_CROSS_Y-24,V_CROSS_X1-V_CROSS_X0+20,48}),0);for(int k=0;k<3;k++)SPOT(v_bottom(k),-1);
#undef SPOT
 return n;
}
/* Il comando evidenziato e' quello piu' vicino al punto scelto: resta valido anche se la scheda cambia. */
static Spot focused(void){
 Spot s[80];int n=spots(s),best=0;long top=1L<<30;
 for(int i=0;i<n;i++){SDL_Rect r=s[i].r;long dx=focus_x<r.x?r.x-focus_x:focus_x>r.x+r.w?focus_x-r.x-r.w:0,dy=focus_y<r.y?r.y-focus_y:focus_y>r.y+r.h?focus_y-r.y-r.h:0,d=dx*dx+dy*dy;if(d<top){top=d;best=i;}}
 return s[best];
}
static void focus_move(int dx,int dy){
 Spot s[80],from=focused();int n=spots(s),best=-1;float top=1e9f;SDL_Rect a=from.r;
 for(int i=0;i<n;i++){SDL_Rect b=s[i].r;
  int ahead=dx>0?b.x-(a.x+a.w):dx<0?a.x-(b.x+b.w):dy>0?b.y-(a.y+a.h):a.y-(b.y+b.h);if(ahead<-4)continue;
  int ca=dx?a.y+a.h/2:a.x+a.w/2,lo=dx?b.y:b.x,hi=lo+(dx?b.h:b.w),aside=ca<lo?lo-ca:ca>hi?ca-hi:0,centre=abs(ca-(lo+hi)/2);
  float score=ahead+aside*2.5f+centre*.05f;if(score<top){top=score;best=i;}}
 if(best>=0){focus_x=s[best].r.x+s[best].r.w/2;focus_y=s[best].r.y+s[best].r.h/2;}
}
/* Muove un comando graduale; si ferma sul valore di riposo, cosi' il filtro torna al centro senza mirare. */
static void nudge(int kind,float amount){
 float *v=NULL,lo=0,hi=1,rest=-9,fine=1;AudioDeck *d=&audio.deck[active];
 audio_lock(&audio);
 switch(kind){case 0:v=&audio.cross;rest=.5f;stop_automix_by_hand();break;
 case 2:case 3:v=&audio.deck[kind-2].pitch;lo=.8f;hi=1.2f;rest=1;fine=.15f;break;case 4:case 5:v=&audio.deck[kind-4].volume;break;
 case 6:case 7:case 8:v=&d->eq[kind-6];hi=2;rest=1;break;case 16:v=&d->feedback;hi=.8f;break;case 17:v=&d->delay_seconds;lo=.04f;hi=.95f;break;
 case 18:v=&d->filter;lo=-1;rest=0;break;case 19:v=&d->gain;hi=2;rest=1;break;case 21:v=&d->wet;break;case 22:v=&audio.master;break;case 23:v=&audio.cue_volume;break;case 24:v=&audio.cue_mix;break;
 case 40:case 41:v=&audio.deck[kind-40].sweep;lo=-1;rest=0;break;default:break;}
 if(v&&!arrow_stop){float old=*v,now=clamp(old+amount*fine*(hi-lo),lo,hi);if((old<rest-1e-4f&&now>=rest)||(old>rest+1e-4f&&now<=rest)){now=rest;arrow_stop=1;}*v=now;}
 audio_unlock(&audio);
}
static void arrow_step(float amount,int first){
 int dir=arrow_x?arrow_x:-arrow_y;
 if(keys_held&KEY_X){nudge(focused().kind,dir*amount);}
 else if(keys_held&KEY_R){keys_used|=KEY_R;nudge(arrow_x?0:4+active,dir*amount);}
 else if(keys_held&KEY_L){keys_used|=KEY_L;nudge(arrow_x?40+active:2+active,dir*amount);}
 else if(first)focus_move(arrow_x,arrow_y);
}
static void keys_update(float dt){
 if(!KEYS_ONLY||(!arrow_x&&!arrow_y))return;
 if(browsing||help||config){arrow_x=arrow_y=0;return;}
 arrow_time+=dt;if(arrow_time<.3f)return;
 if(keys_held)arrow_step(dt*.7f,0);else if(arrow_time>.4f){arrow_time-=.1f;focus_move(arrow_x,arrow_y);}
}
/* Mentre si scratcha il quadrato taglia il suono finche' e' premuto, come il crossfader con l'altra mano. */
static int cut_deck=-1;
static void cut_set(int deck){audio_lock(&audio);if(cut_deck>=0)audio.deck[cut_deck].cut=0;cut_deck=deck;if(deck>=0)audio.deck[deck].cut=1;audio_unlock(&audio);}
static void keys_reset(void){cut_set(-1);keys_held=keys_used=arrow_x=arrow_y=0;}
/* Ritorna 1 se il tasto e' stato usato qui. */
static int keys_event(int b,int down){
 if(!KEYS_ONLY)return 0;
 int dx=b==SDL_CONTROLLER_BUTTON_DPAD_RIGHT?1:b==SDL_CONTROLLER_BUTTON_DPAD_LEFT?-1:0,dy=b==SDL_CONTROLLER_BUTTON_DPAD_DOWN?1:b==SDL_CONTROLLER_BUTTON_DPAD_UP?-1:0;
 int key=b==SDL_CONTROLLER_BUTTON_A?KEY_X:b==SDL_CONTROLLER_BUTTON_LEFTSHOULDER?KEY_L:b==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER?KEY_R:0;
 if(b==SDL_CONTROLLER_BUTTON_X){
  if(!down&&cut_deck>=0){cut_set(-1);return 1;}
  if(down&&!select_held&&!browsing)for(int i=0;i<2;i++)if(stick_scratching[i]){cut_set(i);return 1;}
 }
 if(!down){
  if(dx||dy){if(dx==arrow_x&&dy==arrow_y)arrow_x=arrow_y=0;return 1;}
  if(key&&(keys_held&key)){keys_held&=~key;if(key!=KEY_X&&!(keys_used&key)&&!browsing)active=key==KEY_R;keys_used&=~key;return 1;}
  return 0;}
 if(browsing||help||config)return 0;
 if(select_held){
  if(key==KEY_X&&expanded){SDL_Rect r=focused().r;for(int i=0;i<2;i++)for(int k=0;k<8;k++){SDL_Rect q=cell(v_pads(i,k/4),4,k%4);if(q.x==r.x&&q.y==r.y){active=i;pad(k,1);select_used=1;return 1;}}}
  if(dy){jump(-4*dy);select_used=1;return 1;}
  if(b==SDL_CONTROLLER_BUTTON_START){expanded=!expanded;select_used=1;return 1;}
  return 0;}
 if(dx||dy){arrow_x=dx;arrow_y=dy;arrow_time=0;arrow_stop=0;arrow_step(.02f,1);return 1;}
 if(key==KEY_X){Spot s=focused();if(s.kind>=0){keys_held|=KEY_X;if(s.kind==4||s.kind==5)active=s.kind-4;else if(s.kind==2||s.kind==3)active=s.kind-2;}else{click_vita(s.r.x+s.r.w/2,s.r.y+s.r.h/2,0);drag=-1;}return 1;}
 if(key){keys_held|=key;keys_used&=~key;return 1;}
 if(b==SDL_CONTROLLER_BUTTON_START){toggle();return 1;}
 return 0;
}
/* Una levetta sola: comanda il piatto del deck attivo. */
static void keys_stick(int axis,Sint16 value){
 static int deck;if(deck!=active&&!stick_scratching[deck]){stick_axes[active][0]=stick_axes[deck][0];stick_axes[active][1]=stick_axes[deck][1];stick_axes[deck][0]=stick_axes[deck][1]=0;deck=active;}
 controller_stick_axis(deck,axis,value);
}
static void focus_draw(void){
 if(!KEYS_ONLY||browsing||help||config)return;
 Spot s=focused();int hot=keys_held&KEY_X;for(int k=1;k<=4;k++){color(255,hot?120:214,hot?40:64,255);SDL_Rect r={s.r.x-k,s.r.y-k,s.r.w+2*k,s.r.h+2*k};SDL_RenderDrawRect(renderer,&r);}
}
/* SELECT tenuto premuto: i comandi da mixaggio senza toccare lo schermo. */
static int select_button(int b){
 switch(b){case SDL_CONTROLLER_BUTTON_A:loop_toggle();return 1;case SDL_CONTROLLER_BUTTON_X:kill_toggle(active);return 1;case SDL_CONTROLLER_BUTTON_Y:echo_exit(active);return 1;
 case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:cue_monitor(0);return 1;case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:cue_monitor(1);return 1;
 case SDL_CONTROLLER_BUTTON_DPAD_LEFT:loop_scale(.5f);return 1;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:loop_scale(2);return 1;default:return 0;}
}
/* ---- Controller esterno (DualShock 4 o simile). Facoltativo: senza, non cambia niente. ----
   L2 e R2 sono graduali: spingono il filtro del deck attivo e lasciandoli torna dov'era.
   Con SELECT (SHARE) premuto muovono invece il crossfader, piu' veloce se si preme di piu'. */
static SDL_GameController *controller;
static float trigger_level[2],trigger_base;static int trigger_deck=-1,trigger_cross;
static void controller_trigger(int side,Sint16 value){
#ifdef __vita__
 /* L e R della Vita non sono grilletti: si ascolta solo un controller esterno. */
 SceCtrlPortInfo info;if(sceCtrlGetControllerPortInfo(&info)<0||!(info.port[1]&(SCE_CTRL_TYPE_DS3|SCE_CTRL_TYPE_DS4)))return;
#endif
 trigger_level[side]=clamp((value/32767.f-.06f)/.94f,0,1);
 int resting=trigger_level[0]<=0&&trigger_level[1]<=0;
 audio_lock(&audio);
 if(resting||select_held){if(trigger_deck>=0)audio.deck[trigger_deck].sweep=trigger_base;trigger_deck=-1;trigger_cross=!resting;}
 else if(!trigger_cross&&!browsing){if(trigger_deck<0){trigger_deck=active;trigger_base=audio.deck[active].sweep;}audio.deck[trigger_deck].sweep=clamp(trigger_base+trigger_level[1]-trigger_level[0],-1,1);}
 audio_unlock(&audio);
}
/* Nell'elenco dei brani, tenendo premuto su o giu' si scorre da soli. */
static int list_hold;static float list_time;
static void controller_update(float dt){
 if(!browsing)list_hold=0;
 if(list_hold){list_time+=dt;while(list_time>.35f){list_time-=.05f;action(list_hold>0?SDLK_DOWN:SDLK_UP,0);}}
 keys_update(dt);
 static int lit=-1;static SDL_GameController *lit_on;
 if(trigger_cross&&select_held){select_used=1;audio_lock(&audio);audio.cross=clamp(audio.cross+(trigger_level[1]-trigger_level[0])*dt*2,0,1);stop_automix_by_hand();audio_unlock(&audio);}
 /* La luce dice quale deck comandano i tasti: verde A, arancio B. */
 if(controller&&(lit!=active||lit_on!=controller)){lit=active;lit_on=controller;SDL_GameControllerSetLED(controller,active?255:0,active?90:200,active?0:60);}
}
static void controller_event(const SDL_Event *e){
 if(e->type==SDL_CONTROLLERDEVICEADDED){if(!controller){controller=SDL_GameControllerOpen(e->cdevice.which);if(controller&&!HANDHELD_UI)message("Controller collegato: F1 per i comandi");}return;}
 if(e->type==SDL_CONTROLLERDEVICEREMOVED){
  if(controller&&SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller))==e->cdevice.which){
   /* Se si scarica a meta' serata non deve restare niente di premuto. */
   SDL_GameControllerClose(controller);controller=NULL;select_held=0;list_hold=0;keys_reset();for(int i=0;i<2;i++)for(int k=0;k<2;k++)controller_stick_axis(i,k,0);
   trigger_level[0]=trigger_level[1]=0;trigger_cross=0;if(trigger_deck>=0){audio_lock(&audio);audio.deck[trigger_deck].sweep=trigger_base;audio_unlock(&audio);trigger_deck=-1;}message("Controller scollegato");}
  return;}
 if((e->type==SDL_CONTROLLERBUTTONDOWN||e->type==SDL_CONTROLLERBUTTONUP)&&(e->cbutton.button==SDL_CONTROLLER_BUTTON_DPAD_UP||e->cbutton.button==SDL_CONTROLLER_BUTTON_DPAD_DOWN)){list_hold=e->type==SDL_CONTROLLERBUTTONUP||!browsing?0:e->cbutton.button==SDL_CONTROLLER_BUTTON_DPAD_DOWN?1:-1;list_time=0;}
 if((e->type==SDL_CONTROLLERBUTTONDOWN||e->type==SDL_CONTROLLERBUTTONUP)&&keys_event(e->cbutton.button,e->type==SDL_CONTROLLERBUTTONDOWN))return;
 if(KEYS_ONLY&&e->type==SDL_CONTROLLERAXISMOTION&&e->caxis.axis<=SDL_CONTROLLER_AXIS_LEFTY){keys_stick(e->caxis.axis,e->caxis.value);return;}
 if(e->type==SDL_CONTROLLERAXISMOTION){if(e->caxis.axis==SDL_CONTROLLER_AXIS_LEFTX)controller_stick_axis(0,0,e->caxis.value);else if(e->caxis.axis==SDL_CONTROLLER_AXIS_LEFTY)controller_stick_axis(0,1,e->caxis.value);else if(e->caxis.axis==SDL_CONTROLLER_AXIS_RIGHTX)controller_stick_axis(1,0,e->caxis.value);else if(e->caxis.axis==SDL_CONTROLLER_AXIS_RIGHTY)controller_stick_axis(1,1,e->caxis.value);else if(e->caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT||e->caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT)controller_trigger(e->caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT,e->caxis.value);}
 else if(e->type==SDL_CONTROLLERBUTTONDOWN){if(select_held&&!browsing&&select_button(e->cbutton.button))select_used=1;else switch(e->cbutton.button){case SDL_CONTROLLER_BUTTON_A:action(browsing?SDLK_RETURN:SDLK_SPACE,0);break;case SDL_CONTROLLER_BUTTON_B:/* Mai chiudere il programma con un tasto che si preme per sbaglio. */if(browsing)action(SDLK_LEFT,0);else if(help||config)help=config=0;else cue(select_held);select_used=1;break;case SDL_CONTROLLER_BUTTON_X:action(browsing?SDLK_q:SDLK_y,0);break;case SDL_CONTROLLER_BUTTON_Y:action(SDLK_l,0);break;case SDL_CONTROLLER_BUTTON_START:action(SDLK_x,0);break;case SDL_CONTROLLER_BUTTON_DPAD_UP:action(SDLK_UP,0);break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:action(SDLK_DOWN,0);break;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:action(SDLK_LEFT,0);break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:action(SDLK_RIGHT,0);break;case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:if(browsing)action(SDLK_PAGEUP,0);else if(trigger_level[0]<.05f)active=0;break;case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:if(browsing)action(SDLK_PAGEDOWN,0);else if(trigger_level[1]<.05f)active=1;break;case SDL_CONTROLLER_BUTTON_BACK:select_held=1;select_used=0;break;default:break;}}
 else if(e->type==SDL_CONTROLLERBUTTONUP&&e->cbutton.button==SDL_CONTROLLER_BUTTON_BACK){if(!select_used&&!browsing)help=!help;select_held=0;}
}
/* Sulla Vita il carattere va tenuto tutto in memoria: mentre si aggiorna, la cartella del programma non si legge. */
static TTF_Font *open_font(const char *path,int size){
#ifdef __vita__
 static void *data;static size_t length;if(!data)data=SDL_LoadFile(path,&length);return data?TTF_OpenFontRW(SDL_RWFromConstMem(data,(int)length),1,size):NULL;
#else
 return TTF_OpenFont(path,size);
#endif
}
int main(int argc,char **argv){
 int width=1024,height=769;const char *dir="music";
 for(int i=1;i<argc;i++){
  if(!strcmp(argv[i],"--vita-window"))handheld_preview=1;
  else if(!strcmp(argv[i],"--psp-window"))handheld_preview=2;
  else if(!strcmp(argv[i],"--smoke"))smoke=1;
  else if(argv[i][0]!='-')dir=argv[i];
 }
#ifdef __PSP__
 width=480;height=272;dir="ms0:/MUSIC";
#elif defined(__vita__)
 width=960;height=544;asset_root="app0:/assets";dir="ux0:/data/vitadj/music";
#endif
#if !HANDHELD_UI
 if(handheld_preview){width=handheld_preview==2?480:960;height=handheld_preview==2?272:544;}
#endif
#ifdef __PSP__
 scePowerSetClockFrequency(333,333,166);/* di suo la PSP va a 222 */
#endif
#ifdef __vita__
 /* Velocita' piena: caricare un brano mentre l'altro suona non deve far saltare l'audio. */
 sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(),SCE_KERNEL_CPU_MASK_USER_0);
 scePowerSetArmClockFrequency(444);scePowerSetBusClockFrequency(222);scePowerSetGpuClockFrequency(222);scePowerSetGpuXbarClockFrequency(166);
#endif
 expanded=!HANDHELD_ACTIVE;
 const char *asset_override=getenv("VITADJ_ASSET_ROOT");if(asset_override&&*asset_override)asset_root=asset_override;
 handheld_scale_x=(float)width/W;handheld_scale_y=(float)height/H;
 if(smoke&&getenv("VITADJ_PREVIEW_EXPANDED"))expanded=1;
 SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");if(HANDHELD_ACTIVE)SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"1");
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER)||TTF_Init()){fprintf(stderr,"SDL init failed: %s\n",SDL_GetError());return 1;}
#if HANDHELD_UI
 window=SDL_CreateWindow("Vita DJ",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS);
#else
 window=SDL_CreateWindow(handheld_preview?"Vita DJ - anteprima PS Vita (960x544)":"Vita DJ " DJ_VERSION,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,handheld_preview?SDL_WINDOW_BORDERLESS:SDL_WINDOW_RESIZABLE);
#endif
 if(!window)return 1;
 SDL_ShowWindow(window);SDL_RaiseWindow(window);
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);if(!renderer)return 1;
#if HANDHELD_UI
 (void)width;
#else
 if(!handheld_preview)SDL_RenderSetLogicalSize(renderer,W,H);
#endif
 SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
 char p[512];snprintf(p,sizeof(p),"%s/font.ttf",asset_root);
#ifdef __PSP__
 font=open_font(p,11);small=open_font(p,9);
#elif defined(__vita__)
 font=open_font(p,22);small=open_font(p,16);
#else
 font=open_font(p,handheld_preview==2?11:handheld_preview?22:16);small=open_font(p,handheld_preview==2?9:handheld_preview?16:13);
#endif
 SDL_Texture *discs[2]={texture("disc0.bmp",1),texture("disc1.bmp",1)};platter_base_texture=make_platter_base();
 if(!font||!small||!discs[0]||!discs[1]||!platter_base_texture){fprintf(stderr,"Assets mancanti\n");return 1;}
 language_load();
 if(!audio_init(&audio,NULL)){fprintf(stderr,"Audio: %s\n",SDL_GetError());message("Audio non disponibile: controlla l'uscita del sistema");}
 audio_lock(&audio);restore_settings();audio_unlock(&audio);full_path(dir,music_dir,sizeof(music_dir));for(int i=0;i<2;i++){snprintf(browser_saved_path[i],sizeof(browser_saved_path[i]),"%s",music_dir);DIR *m=opendir(music_dir);browser_saved_root[i]=m==NULL;if(m)closedir(m);}browser_state_load();queue_load();if(!smoke&&!getenv("VITADJ_NO_UPDATE"))update_load();decks[0].parked=decks[1].parked=1;for(int i=0;i<2;i++)for(int j=0;j<8;j++)decks[i].next_hot[j]=-1;
 for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_IsGameController(i)){controller=SDL_GameControllerOpen(i);break;}
 if(smoke){Track *t=calloc(1,sizeof(*t));if(!t)return 1;t->frames=DJ_RATE*10;t->pcm=calloc(t->frames*2,sizeof(int16_t));if(!t->pcm){track_free(t);return 1;}for(int i=0;i<DJ_WAVE;i++)t->wave[i]=.16f+.8f*fabsf(sinf(i*.071f)*sinf(i*.013f));snprintf(t->name,sizeof(t->name),"Demo.mp3");decks[0].next=t;decks[0].changing=decks[0].autoplay=1;}
 Uint32 previous=SDL_GetTicks();int frames=0;
 while(running){SDL_Event e;while(SDL_PollEvent(&e)){
 int shift=(SDL_GetModState()&KMOD_SHIFT)!=0;
 if(e.type==SDL_QUIT)running=0;
 else if(e.type==SDL_KEYDOWN&&!e.key.repeat){control_modifier=(e.key.keysym.mod&KMOD_CTRL)!=0;action(e.key.keysym.sym,shift);control_modifier=0;}
 else if(e.type==SDL_DROPFILE){load(active,e.drop.file);SDL_free(e.drop.file);}
 else if(e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){float x,y;mouse_coordinates(e.button.x,e.button.y,&x,&y);pointer_down(x,y,1,0,0,shift);}
 else if(e.type==SDL_MOUSEBUTTONUP&&e.button.button==SDL_BUTTON_LEFT)pointer_up(1,0,0);
 else if(e.type==SDL_MOUSEMOTION){float x,y;mouse_coordinates(e.motion.x,e.motion.y,&x,&y);pointer_move(x,y,1,0,0);}
 else if(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERMOTION||e.type==SDL_FINGERUP){float x,y;touch_coordinates(&e.tfinger,&x,&y);if(e.type==SDL_FINGERDOWN){pointer_down(x,y,2,e.tfinger.touchId,e.tfinger.fingerId,select_held);select_used=1;}else if(e.type==SDL_FINGERMOTION)pointer_move(x,y,2,e.tfinger.touchId,e.tfinger.fingerId);else pointer_up(2,e.tfinger.touchId,e.tfinger.fingerId);}
 else if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST)release_pointers();
 else if(e.type==SDL_MOUSEWHEEL){audio_lock(&audio);audio.deck[active].pitch=clamp(audio.deck[active].pitch+e.wheel.y*.005f,.5f,2);audio_unlock(&audio);}
 else controller_event(&e);
 }
 Uint32 now=SDL_GetTicks();float dt=(now-previous)/1000.f;previous=now;dt=fminf(dt,.1f);
#ifdef __vita__
 /* Durante un mix la console non deve addormentarsi. */
 if(view[0].playing||view[1].playing||recording.on)sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
#endif
 if(smoke)dt=1.f/60.f;
 controller_update(dt);update(dt);update_watch();render(discs,dt);
 if(smoke&&frames==239){SDL_Surface *shot=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);if(shot){SDL_RenderReadPixels(renderer,NULL,shot->format->format,shot->pixels,shot->pitch);SDL_SaveBMP(shot,"build/preview.bmp");SDL_FreeSurface(shot);}}
 if(smoke&&++frames>=240){if(decks[0].changing||!view[0].track||!view[0].playing){fprintf(stderr,"Animation smoke failed\n");return 2;}puts("Animation smoke passed");running=0;}
 SDL_Delay(1);
 }
 update_stop();picker_close();recording_stop(&recording,&audio);
 for(int i=0;i<2;i++){if(decks[i].job){SDL_WaitThread(decks[i].job->thread,NULL);track_free(decks[i].job->result);free(decks[i].job);}track_free(decks[i].next);library_store_deck(i);}
 audio_close(&audio);if(controller)SDL_GameControllerClose(controller);SDL_DestroyTexture(platter_base_texture);for(int i=0;i<2;i++){SDL_DestroyTexture(discs[i]);if(decks[i].cover_texture)SDL_DestroyTexture(decks[i].cover_texture);}TTF_CloseFont(font);TTF_CloseFont(small);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);TTF_Quit();SDL_Quit();if(update_reboot)update_restart();return 0;
}
