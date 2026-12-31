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
#include "audio.h"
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
#define HANDHELD_ACTIVE (HANDHELD_UI || handheld_preview)
#define TAU 6.283185307f
typedef struct {SDL_Thread *thread;SDL_atomic_t done,progress;Track *result;char path[1024],error[256];int autoplay;} LoadJob;
typedef struct {LoadJob *job;Track *next;const Track *cover_owner;SDL_Texture *cover_texture;float time,angle,arm_deploy;int changing,loop_beats,autoplay;double next_cue,next_hot[8];float parked;} DeckUI;
typedef struct {Track *track;double position,cue,hot[8],loop_start,loop_end;int playing,loop,pad_mode,fx,scratching,fx_enabled,effects[8];float pitch,gain,volume,eq[3],wet,filter,peak,feedback,delay_seconds;int delay_on;} View;
static SDL_Renderer *renderer;static SDL_Window *window;static TTF_Font *font,*small;static SDL_Texture *platter_base_texture;
static Audio audio;static Recording recording;static DeckUI decks[2];static View view[2];
static char tracks[MAX_TRACKS][1024];static int track_count,selection,active,browsing,running=1;
static int picker_deck=-1,help,config,panel_mode,drag=-1,automix,auto_target=-1,video,smoke;
static int handheld_preview;
typedef struct {char name[256],path[1024];int directory;} BrowserEntry;
static BrowserEntry browser_entries[MAX_BROWSER_ENTRIES];
static int browser_count,browser_selection,browser_root=1;
static char browser_path[1024];
static char browser_saved_path[2][1024];
static int browser_saved_root[2]={1,1};
static int expanded=1;
static float auto_elapsed,auto_from,status_time,mix_cross,mix_master,mix_peak,auto_duration=8.f;static int record_overflow,auto_used[2],automix_loading[2],auto_fade_active,auto_to;static char status[256];
static float tap_period[2];static Uint32 last_tap[2];
static int control_modifier;
static void automix_stop(void){automix=0;auto_target=-1;auto_fade_active=0;automix_loading[0]=automix_loading[1]=0;}
static void automix_toggle(void){
 if(automix){if(auto_fade_active){int chosen=audio.cross>=.5f?1:0;audio_lock(&audio);audio.cross=(float)chosen;audio.deck[1-chosen].playing=0;audio_unlock(&audio);active=chosen;}automix_stop();}
 else{automix=1;auto_target=-1;auto_fade_active=0;auto_used[0]=auto_used[1]=0;}
}
static float handheld_scale_x=1.f,handheld_scale_y=1.f;
static void vita_layout(int i,float *cx,float *cy,float *diameter);
static void click_vita(int x,int y,int shifted);
static void drag_control_vita(int kind,int x,int y);
typedef struct {int source;SDL_FingerID finger;SDL_TouchID touch;PlatterDragScaled platter;} ScratchGesture;
static ScratchGesture gestures[2];static SDL_FingerID control_finger;static SDL_TouchID control_touch;static int touch_control;
static Sint16 stick_axes[2][2];static int stick_scratching[2];
static const char *fx_names[8]={"DELAY","LOW PASS","HIGH PASS","DRIVE","CRUSH","TREMOLO","FLANGER","REVERB"};
static const char *asset_root="assets";
static SDL_Color white={194,213,209,255},green={100,240,169,255};
static void platter_layout(int i,float *cx,float *cy,float *diameter){
 if(HANDHELD_ACTIVE&&!expanded){*cx=i?813.f:152.f;*cy=310.f;*diameter=276.f;}
 else{*cx=124.f+661.f*i;*cy=234.f;*diameter=HANDHELD_ACTIVE?164.f:194.f;}
}
static void load(int i,const char *path);
static void queue_add(const char *path);
static float clamp(float x,float a,float b){return x<a?a:x>b?b:x;}
static void message(const char *s){snprintf(status,sizeof(status),"%s",s);status_time=6;}
static SDL_Texture *texture(const char *name,int key){char p[512];snprintf(p,sizeof(p),"%s/%s",asset_root,name);SDL_Surface *s=SDL_LoadBMP(p);if(!s){fprintf(stderr,"%s\n",SDL_GetError());return NULL;}if(key)SDL_SetColorKey(s,SDL_TRUE,SDL_MapRGB(s->format,255,0,255));SDL_Texture *t=SDL_CreateTextureFromSurface(renderer,s);SDL_FreeSurface(s);return t;}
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
 SDL_Texture *result=SDL_CreateTextureFromSurface(renderer,surface);SDL_FreeSurface(surface);if(result)SDL_SetTextureBlendMode(result,SDL_BLENDMODE_BLEND);return result;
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
 SDL_Texture *texture=SDL_CreateTextureFromSurface(renderer,round);SDL_FreeSurface(round);if(texture)SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);return texture;
}
static void ensure_cover(int i){DeckUI *u=&decks[i];const Track *track=view[i].track;if(u->cover_owner==track)return;if(u->cover_texture)SDL_DestroyTexture(u->cover_texture);u->cover_texture=NULL;u->cover_owner=track;if(track&&track->cover)u->cover_texture=make_cover_texture(track);}
static void draw_record_center(int i,float cx,float cy,float diameter,float angle){ensure_cover(i);if(decks[i].cover_texture){int size=(int)lrintf(diameter*.36f);SDL_Rect label={(int)lrintf(cx)-size/2,(int)lrintf(cy)-size/2,size,size};SDL_RenderCopyEx(renderer,decks[i].cover_texture,NULL,&label,angle,NULL,SDL_FLIP_NONE);}int r=(int)lrintf(diameter*.038f);if(r<3)r=3;if(r>8)r=8;for(int y=-r;y<=r;y++){int w=(int)sqrtf((float)(r*r-y*y));int shade=118+(r-abs(y))*9;color(32,38,38,255);SDL_RenderDrawLine(renderer,(int)cx-w-1,(int)cy+y+1,(int)cx+w+1,(int)cy+y+1);color(shade,shade+5,shade+7,255);SDL_RenderDrawLine(renderer,(int)cx-w,(int)cy+y,(int)cx+w,(int)cy+y);}color(222,231,228,255);SDL_RenderDrawLine(renderer,(int)cx-r/2,(int)cy-r/2,(int)cx+r/3,(int)cy-r/2);color(80,90,91,255);SDL_RenderDrawPoint(renderer,(int)cx+r/3,(int)cy+r/3);}
static void fill(int x,int y,int w,int h,int r,int g,int b){color(r,g,b,255);SDL_Rect box={x,y,w,h};SDL_RenderFillRect(renderer,&box);}
static void text(const char *s,int x,int y,SDL_Color c,int tiny){SDL_Surface *p=TTF_RenderUTF8_Blended(tiny?small:font,s,c);if(!p)return;SDL_Texture *t=SDL_CreateTextureFromSurface(renderer,p);SDL_Rect b={x,y,p->w,p->h};SDL_RenderCopy(renderer,t,NULL,&b);SDL_DestroyTexture(t);SDL_FreeSurface(p);}
static void clipped(const char *s,int x,int y,int w,int h,SDL_Color c,int tiny){SDL_Rect b={x,y,w,h};SDL_RenderSetClipRect(renderer,&b);text(s,x,y,c,tiny);SDL_RenderSetClipRect(renderer,NULL);}
static void button(const char *s,int x,int y,int w,int h,int on){
 fill(x,y,w,h,on?34:20,on?82:26,on?60:27);color(on?96:113,on?232:132,on?160:124,255);SDL_Rect b={x,y,w,h};SDL_RenderDrawRect(renderer,&b);clipped(s,x+4,y+5,w-8,h-6,on?green:white,1);
}
static void touch_button(const char *s,int x,int y,int w,int h,int on){
 fill(x,y,w,h,on?38:19,on?91:28,on?66:31);color(on?112:130,on?246:150,on?177:141,255);SDL_Rect b={x,y,w,h};SDL_RenderDrawRect(renderer,&b);clipped(s,x+5,y+(h-27)/2,w-10,27,on?green:white,0);
}
static void pad_button(const char *s,int x,int y,int on){
 color(9,20,21,180);SDL_Rect strip={x,y+28,70,19};SDL_RenderFillRect(renderer,&strip);
 clipped(s,x+3,y+30,65,17,white,1);if(on){color(180,255,223,255);SDL_Rect edge={x-1,y-1,72,49};SDL_RenderDrawRect(renderer,&edge);}
}
static void snapshot(void){audio_lock(&audio);mix_cross=audio.cross;mix_master=audio.master;mix_peak=audio.peak;record_overflow=audio.record_overflow;for(int i=0;i<2;i++){AudioDeck *d=&audio.deck[i];View *v=&view[i];v->track=d->track;v->position=d->position;v->cue=d->cue;memcpy(v->hot,d->hot,sizeof(v->hot));v->loop_start=d->loop_start;v->loop_end=d->loop_end;v->playing=d->playing;v->loop=d->loop;v->pad_mode=d->pad_mode;v->fx=d->fx;v->pitch=d->pitch;v->gain=d->gain;v->volume=d->volume;memcpy(v->eq,d->eq,sizeof(v->eq));v->wet=d->wet;v->filter=d->filter;v->peak=d->peak;v->delay_on=d->delay_on;v->scratching=d->scratching;v->fx_enabled=d->fx_enabled;v->feedback=d->feedback;v->delay_seconds=d->delay_seconds;for(int e=0;e<8;e++)v->effects[e]=audio_fx_active(d,e);}audio_unlock(&audio);}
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
static void library_filename(char *path,size_t cap){
#ifdef __vita__
 snprintf(path,cap,"ux0:/data/vitadj/library.tsv");mkdir("ux0:/data",0777);mkdir("ux0:/data/vitadj",0777);
#elif defined(__PSP__)
 snprintf(path,cap,"ms0:/PSP/GAME/VitaDJ/library.tsv");mkdir("ms0:/PSP/GAME/VitaDJ",0777);
#else
 snprintf(path,cap,"vitadj-library.tsv");
#endif
}
static void library_load_track(Track *t,double *cue_pos,double hot[8]){*cue_pos=0;for(int i=0;i<8;i++)hot[i]=-1;if(!t)return;char file[256],line[1400];library_filename(file,sizeof(file));FILE *f=fopen(file,"r");if(!f)return;while(fgets(line,sizeof(line),f)){char *tab=strchr(line,'\t');if(!tab)continue;*tab++=0;if(strcmp(line,t->path))continue;float bpm;double beat,cue_value,h[8];int n=sscanf(tab,"%f\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf\t%lf",&bpm,&beat,&cue_value,&h[0],&h[1],&h[2],&h[3],&h[4],&h[5],&h[6],&h[7]);if(n==11&&isfinite(bpm)&&bpm>=60&&bpm<=200&&isfinite(beat)&&isfinite(cue_value)){if(bpm>0)t->bpm=bpm;t->beat=fmax(0,fmin(beat,t->frames-1));*cue_pos=fmax(0,fmin(cue_value,t->frames-1));for(int i=0;i<8;i++)hot[i]=isfinite(h[i])&&h[i]>=0&&h[i]<t->frames?h[i]:-1;}break;}fclose(f);}
static void library_store_deck(int index){if(index<0||index>1)return;char file[256],temp[300];double cue_value,hot[8];float bpm;double beat;char path[1024];audio_lock(&audio);AudioDeck *d=&audio.deck[index];if(!d->track||!d->track->path[0]){audio_unlock(&audio);return;}snprintf(path,sizeof(path),"%s",d->track->path);bpm=d->track->bpm;beat=d->track->beat;cue_value=d->cue;memcpy(hot,d->hot,sizeof(hot));audio_unlock(&audio);library_filename(file,sizeof(file));snprintf(temp,sizeof(temp),"%s.tmp",file);FILE *in=fopen(file,"r"),*out=fopen(temp,"w");if(!out){if(in)fclose(in);return;}char line[1400];while(in&&fgets(line,sizeof(line),in)){char *tab=strchr(line,'\t');if(tab){*tab=0;int same=!strcmp(line,path);*tab='\t';if(same)continue;}fputs(line,out);}if(in)fclose(in);fprintf(out,"%s\t%.5f\t%.3f\t%.3f",path,bpm,beat,cue_value);for(int i=0;i<8;i++)fprintf(out,"\t%.3f",hot[i]);fputc('\n',out);int ok=fclose(out)==0;if(ok)rename(temp,file);else remove(temp);}
static void browser_refresh(void){browser_count=browser_selection=0;if(browser_root){
#ifdef __PSP__
 const char *mounts[]={"ms0:/","ef0:/",NULL};
#else
 const char *mounts[]={"ux0:/","uma0:/","imc0:/","xmc0:/","ur0:/","grw0:/","gro0:/","app0:/","appmeta0:/","addcont0:/","bgdl0:/","os0:/","pd0:/","sa0:/","tm0:/","ud0:/","vd0:/","vs0:/",NULL};
#endif
 for(int i=0;mounts[i];i++){DIR *d=opendir(mounts[i]);if(d){closedir(d);browser_add(mounts[i],mounts[i],1);}}
 }else{browser_add("..","..",1);DIR *d=opendir(browser_path);if(!d)return;struct dirent *de;while((de=readdir(d))&&browser_count<MAX_BROWSER_ENTRIES){if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;char path[1024];size_t plen=strlen(browser_path);int n=snprintf(path,sizeof(path),"%s%s%s",browser_path,plen&&browser_path[plen-1]=='/'?"":"/",de->d_name);if(n<0||n>=(int)sizeof(path))continue;struct stat st;if(stat(path,&st))continue;if(S_ISDIR(st.st_mode))browser_add(de->d_name,path,1);else{size_t len=strlen(de->d_name);if(len>4&&!SDL_strcasecmp(de->d_name+len-4,".mp3"))browser_add(de->d_name,path,0);}}closedir(d);qsort(browser_entries,(size_t)browser_count,sizeof(browser_entries[0]),compare_browser);}}
static void browser_path_remember(void){browser_saved_root[active]=browser_root;snprintf(browser_saved_path[active],sizeof(browser_saved_path[active]),"%s",browser_path);browser_state_save();}
static void browser_open(void){browser_root=browser_saved_root[active];snprintf(browser_path,sizeof(browser_path),"%s",browser_saved_path[active]);browser_refresh();selection=browser_selection;browsing=1;}
static void browser_parent(void){if(browser_root)return;char *slash=strrchr(browser_path,'/');if(slash&&slash>browser_path+4)*slash=0;else{browser_path[0]=0;browser_root=1;}browser_refresh();browser_path_remember();}
static void browser_activate(int n){if(n<0||n>=browser_count)return;BrowserEntry e=browser_entries[n];if(e.directory){if(browser_root){snprintf(browser_path,sizeof(browser_path),"%s",e.path);browser_root=0;}else if(!strcmp(e.name,"..")){browser_parent();return;}else snprintf(browser_path,sizeof(browser_path),"%s",e.path);browser_refresh();browser_path_remember();return;}browser_path_remember();load(active,e.path);browsing=0;}
static void scan(const char *dir){DIR *d=opendir(dir);if(!d)return;struct dirent *e;while((e=readdir(d))&&track_count<MAX_TRACKS){size_t n=strlen(e->d_name);if(n>4&&!SDL_strcasecmp(e->d_name+n-4,".mp3")){int k=snprintf(tracks[track_count],1024,"%s/%s",dir,e->d_name);if(k<1024)track_count++;}}closedir(d);qsort(tracks,(size_t)track_count,sizeof(tracks[0]),compare_paths);}
static void queue_add(const char *path){for(int i=0;i<track_count;i++)if(!strcmp(tracks[i],path)){selection=i;return;}if(track_count>=MAX_TRACKS){message("Coda piena: massimo 256 brani");return;}snprintf(tracks[track_count],sizeof(tracks[0]),"%s",path);selection=track_count++;message("Brano aggiunto alla coda");}
static int decode_job(void *data){LoadJob *j=data;j->result=track_decode_progress(j->path,j->error,sizeof(j->error),&j->progress);SDL_AtomicSet(&j->done,1);return 0;}
static void load(int i,const char *path){DeckUI *u=&decks[i];if(u->job||u->changing){message("Cambio disco in corso");automix_loading[i]=0;return;}size_t n=strlen(path);struct stat st;if(n>=1024||n<4||SDL_strcasecmp(path+n-4,".mp3")||stat(path,&st)||!S_ISREG(st.st_mode)){message("Scegli un file MP3 leggibile");automix_loading[i]=0;return;}
 LoadJob *j=calloc(1,sizeof(*j));if(!j){message("Memoria insufficiente");automix_loading[i]=0;return;}j->autoplay=!automix_loading[i];automix_loading[i]=0;snprintf(j->path,sizeof(j->path),"%s",path);j->thread=SDL_CreateThread(decode_job,"mp3-decode",j);if(!j->thread){free(j);message("Impossibile avviare il decoder");return;}u->job=j;message("Caricamento e analisi del brano...");}
static void choose_file(void){
#if defined(__linux__) && !defined(__vita__) && !defined(__PSP__)
 if(picker_deck>=0)return;
 char error[256];if(picker_open(error,sizeof(error)))picker_deck=active;else{message(error);browsing=1;}
#else
 browser_open();
#endif
}
static void toggle(void){if(decks[active].changing){decks[active].autoplay=!decks[active].autoplay;return;}audio_lock(&audio);AudioDeck *d=&audio.deck[active];if(d->track&&!decks[active].changing)d->playing=!d->playing;audio_unlock(&audio);}
static void stop_deck(void){decks[active].autoplay=0;gestures[active].source=0;audio_lock(&audio);audio_scratch_end(&audio.deck[active]);AudioDeck *d=&audio.deck[active];d->playing=d->loop=0;audio_seek(d,0);audio_unlock(&audio);}
static void cue(int set){audio_lock(&audio);AudioDeck *d=&audio.deck[active];if(d->track){if(set)d->cue=d->position;else{d->loop=0;audio_seek(d,d->cue);d->playing=0;}}audio_unlock(&audio);if(set)library_store_deck(active);}
static double beat_frames(const AudioDeck *d){float bpm=d->track&&d->track->bpm>0?d->track->bpm:120;return DJ_RATE*60./bpm;}
static void tap_tempo(void){Uint32 now=SDL_GetTicks();float delta=(now-last_tap[active])/1000.f;last_tap[active]=now;if(delta>.25f&&delta<1.5f){tap_period[active]=tap_period[active]?tap_period[active]*.6f+delta*.4f:delta;audio_lock(&audio);int loaded=audio.deck[active].track!=NULL;if(loaded){audio.deck[active].track->bpm=60/tap_period[active];audio.deck[active].track->beat=audio.deck[active].position;}audio_unlock(&audio);if(loaded)library_store_deck(active);message("Tap tempo: BPM aggiornato");}else{tap_period[active]=0;message("Batti il tempo almeno due volte");}}
static void grid_adjust(float bpm_delta,int beat_steps){char label[80];audio_lock(&audio);Track *t=audio.deck[active].track;if(t){if(bpm_delta&&t->bpm>0)t->bpm=clamp(t->bpm+bpm_delta,60,200);if(beat_steps&&t->bpm>0)t->beat=fmax(0,t->beat+beat_steps*DJ_RATE*60./t->bpm/16.);snprintf(label,sizeof(label),"Beatgrid: BPM %.1f",t->bpm);}audio_unlock(&audio);if(t){library_store_deck(active);message(label);}else message("Carica un brano per modificare il beatgrid");}
static void loop(int beats){audio_lock(&audio);AudioDeck *d=&audio.deck[active];if(d->track){if(d->loop&&decks[active].loop_beats==beats)d->loop=0;else{double length=beat_frames(d)*beats;d->loop_start=d->position;d->loop_end=fmin(d->track->frames-1,d->position+length);d->loop=d->loop_end-d->loop_start>1;decks[active].loop_beats=beats;}}audio_unlock(&audio);}
static void jump(int beats){audio_lock(&audio);AudioDeck *d=&audio.deck[active];d->loop=0;audio_seek(d,d->position+beat_frames(d)*beats);audio_unlock(&audio);}
static void sync_deck(void){audio_lock(&audio);AudioDeck *d=&audio.deck[active],*other=&audio.deck[1-active];if(d->track&&other->track&&d->track->bpm>0&&other->track->bpm>0){float pitch=other->track->bpm*other->pitch/d->track->bpm;d->pitch=clamp(pitch,.5f,2);double beat=beat_frames(d),otherbeat=beat_frames(other);double phase=fmod(fmax(0,other->position-other->track->beat),otherbeat)/otherbeat;double base=floor(fmax(0,d->position-d->track->beat)/beat)*beat+d->track->beat;audio_seek(d,base+phase*beat);audio_unlock(&audio);message("Tempo e fase allineati sui BPM stimati");}else{audio_unlock(&audio);message("SYNC richiede due brani con BPM rilevabile");}}
static void record_toggle(void){if(recording.file){int ok=recording_stop(&recording,&audio);message(ok?recording.path:"Errore durante la registrazione");}else{char error[256];if(recording_start(&recording,&audio,error,sizeof(error)))message("Registrazione WAV avviata");else message(error);}}
static void pad(int n,int shifted){
 audio_lock(&audio);AudioDeck *d=&audio.deck[active];int mode=d->pad_mode;
 if(mode==0&&d->track){if(shifted||d->hot[n]<0)d->hot[n]=d->position;else{d->loop=0;audio_seek(d,d->hot[n]);d->playing=1;}}
 else if(mode==1){if(shifted)audio_fx_reset(d);else audio_fx_toggle(d,n);}

 audio_unlock(&audio);
 if(mode==0)library_store_deck(active);
 if(mode==2){static const int beats[8]={-1,-2,-4,-8,1,2,4,8};jump(beats[n]);}
 if(mode==3){audio_lock(&audio);int exists=audio.sample[n].pcm!=NULL;if(exists&&!shifted){audio.sample[n].position=0;audio.sample[n].playing=1;}audio_unlock(&audio);if(!exists||shifted){char error[256];if(!audio_sampler_capture(&audio,n,active,error,sizeof(error)))message(error);else message("Campione di 2 secondi memorizzato");}}
}
static void save_settings(void){FILE *f=fopen("vitadj-settings.txt","w");if(!f){message("Impossibile salvare le impostazioni");return;}audio_lock(&audio);fprintf(f,"%.4f %.4f\nCUE %.4f %.4f\n",audio.master,audio.cross,audio.cue_volume,audio.cue_mix);for(int i=0;i<2;i++){AudioDeck *d=&audio.deck[i];fprintf(f,"%.4f %.4f %.4f %.4f %.4f %.4f\n",d->gain,d->volume,d->eq[0],d->eq[1],d->eq[2],d->wet);}audio_unlock(&audio);fclose(f);message("Impostazioni salvate");}
static void cue_monitor(int deck){audio_lock(&audio);if(audio.split_cue&&audio.cue_deck==deck)audio.split_cue=0;else{audio.split_cue=1;audio.cue_deck=deck;}int enabled=audio.split_cue;audio_unlock(&audio);message(enabled?"Split cue: master L / anteprima R":"Split cue disattivato");}
static void restore_settings(void){FILE *f=fopen("vitadj-settings.txt","r");if(!f)return;float v[2];if(fscanf(f,"%f %f",&v[0],&v[1])==2&&isfinite(v[0])&&isfinite(v[1])){audio.master=clamp(v[0],0,1);audio.cross=clamp(v[1],0,1);}float cue_volume,cue_mix;if(fscanf(f,"CUE %f %f",&cue_volume,&cue_mix)==2&&isfinite(cue_volume)&&isfinite(cue_mix)){audio.cue_volume=clamp(cue_volume,0,1);audio.cue_mix=clamp(cue_mix,0,1);}for(int i=0;i<2;i++){float x[6];if(fscanf(f,"%f %f %f %f %f %f",&x[0],&x[1],&x[2],&x[3],&x[4],&x[5])!=6)break;int valid=1;for(int j=0;j<6;j++)if(!isfinite(x[j]))valid=0;if(valid){AudioDeck *d=&audio.deck[i];d->gain=clamp(x[0],0,2);d->volume=clamp(x[1],0,1);for(int j=0;j<3;j++)d->eq[j]=clamp(x[j+2],0,2);d->wet=clamp(x[5],0,1);}}fclose(f);}
static void fullscreen(void){Uint32 f=SDL_GetWindowFlags(window);SDL_SetWindowFullscreen(window,f&SDL_WINDOW_FULLSCREEN_DESKTOP?0:SDL_WINDOW_FULLSCREEN_DESKTOP);}
static void action(SDL_Keycode key,int shifted){
 if(key==SDLK_ESCAPE){if(help)help=0;else if(config)config=0;else if(browsing)browsing=0;else running=0;return;}
 if(key==SDLK_F1||key==SDLK_h){help=!help;return;}
 if(browsing){if(key==SDLK_UP&&browser_selection>0)browser_selection--;if(key==SDLK_DOWN&&browser_selection+1<browser_count)browser_selection++;if(key==SDLK_q&&browser_selection<browser_count&&!browser_entries[browser_selection].directory)queue_add(browser_entries[browser_selection].path);if(key==SDLK_RETURN)browser_activate(browser_selection);if(key==SDLK_BACKSPACE||key==SDLK_LEFT){if(browser_root)browsing=0;else browser_parent();}if(key==SDLK_RIGHT&&browser_count)browser_activate(browser_selection);return;}
 if(key>=SDLK_1&&key<=SDLK_8){pad((int)(key-SDLK_1),shifted);return;}
 switch(key){case SDLK_TAB:active=1-active;break;case SDLK_l:case SDLK_RETURN:choose_file();break;case SDLK_b:browsing=1;break;
 case SDLK_SPACE:toggle();break;case SDLK_s:stop_deck();break;case SDLK_c:cue(shifted);break;case SDLK_y:sync_deck();break;case SDLK_x:if(HANDHELD_ACTIVE)expanded=!expanded;break;
 case SDLK_t:tap_tempo();break;
 case SDLK_o:loop(4);break;case SDLK_r:record_toggle();break;
 case SDLK_LEFTBRACKET:audio_lock(&audio);audio.cue_volume=clamp(audio.cue_volume-.05f,0,1);audio_unlock(&audio);break;case SDLK_RIGHTBRACKET:audio_lock(&audio);audio.cue_volume=clamp(audio.cue_volume+.05f,0,1);audio_unlock(&audio);break;case SDLK_SEMICOLON:audio_lock(&audio);audio.cue_mix=clamp(audio.cue_mix-.05f,0,1);audio_unlock(&audio);break;case SDLK_QUOTE:audio_lock(&audio);audio.cue_mix=clamp(audio.cue_mix+.05f,0,1);audio_unlock(&audio);break;
 case SDLK_f:fullscreen();break;case SDLK_a:automix_toggle();break;case SDLK_v:video=!video;break;
 case SDLK_p:config=!config;break;case SDLK_m:audio_lock(&audio);audio.deck[active].pad_mode=(audio.deck[active].pad_mode+1)%4;audio_unlock(&audio);break;
 case SDLK_UP:case SDLK_DOWN:if(control_modifier)grid_adjust(key==SDLK_UP?.1f:-.1f,0);else{audio_lock(&audio);audio.deck[active].pitch=clamp(audio.deck[active].pitch+(key==SDLK_UP?.01f:-.01f),.5f,2);audio_unlock(&audio);}break;
 case SDLK_LEFT:case SDLK_RIGHT:if(control_modifier)grid_adjust(0,key==SDLK_RIGHT?1:-1);else jump(key==SDLK_LEFT?-4:4);break;
 default:break;}}
static void drag_control(int kind,int x,int y){
 audio_lock(&audio);switch(kind){case 0:audio.cross=clamp((x-382)/262.f,0,1);automix=0;auto_target=-1;auto_fade_active=0;break;
 case 1:audio.master=clamp((x-455)/125.f,0,1);break;
 case 2:case 3:audio.deck[kind-2].pitch=clamp(1+(230-y)/460.f,.8f,1.2f);break;
 case 4:case 5:audio.deck[kind-4].volume=HANDHELD_ACTIVE&&!expanded?clamp((542-y)/80.f,0,1):clamp(y>=490?(577-y)/80.f:(327-y)/167.f,0,1);break;
 case 6:case 7:case 8:audio.deck[active].eq[kind-6]=HANDHELD_ACTIVE&&!expanded?clamp((542-y)/40.f,0,2):clamp((577-y)/80.f*2,0,2);break;
 case 9:audio.deck[active].gain=clamp((190-y)/65.f*2,0,2);break;
 case 10:audio.deck[0].wet=clamp((x-423)/42.f,0,1);break;
 case 11:audio.deck[1].wet=clamp((x-623)/42.f,0,1);break;
 case 12:audio.master=clamp((x-259)/55.f,0,1);break;
 case 13:audio.master=clamp((x-491)/42.f,0,1);break;
 case 14:case 15:{int i=kind-14;audio.deck[i].wet=clamp((x-(i?734:73))/206.f,0,1);break;}
 case 16:audio.deck[active].feedback=clamp((x-425)/174.f*.8f,0,.8f);break;
 case 17:audio.deck[active].delay_seconds=clamp((x-425)/174.f*.91f+.04f,.04f,.95f);break;
 case 18:audio.deck[active].filter=clamp((x-425)/174.f*2-1,-1,1);break;
 case 25:audio.cue_volume=clamp((x-476)/126.f,0,1);break;case 26:audio.cue_mix=clamp((x-476)/126.f,0,1);break;
 }audio_unlock(&audio);
}
static void click(int x,int y,int shifted){
 if(HANDHELD_ACTIVE&&!browsing&&!help&&!config){if(expanded&&y>=90&&y<=132&&x>=400&&x<=630){expanded=0;return;}if(!expanded&&y>=620&&y<686){if(x<342){expanded=1;}else if(x<683){expanded=1;panel_mode=1;audio_lock(&audio);audio.deck[active].pad_mode=1;audio_unlock(&audio);}else browser_open();return;}if(expanded&&y>=724&&y<769&&x>680){expanded=0;return;}}
 if(HANDHELD_ACTIVE&&!expanded&&!browsing&&!help&&!config&&y>=88&&y<=124&&x>=392&&x<636){if(x<452){audio_lock(&audio);if(audio.deck[active].track&&audio.deck[active].track->bpm>0)message("BPM rilevato dal brano");else message("Premi T a tempo per impostare i BPM");audio_unlock(&audio);}else if(x<512)sync_deck();else if(x<574){audio_lock(&audio);audio.deck[active].pad_mode=0;audio_unlock(&audio);}else toggle();return;}
 if(help){help=0;return;}
 if(config){if(x<170||x>854||y<155||y>618){config=0;return;}if(y>270&&y<310)fullscreen();if(y>320&&y<360)record_toggle();if(y>370&&y<410)save_settings();if(y>420&&y<460){audio_lock(&audio);audio.master=.8f;audio.cross=.5f;for(int i=0;i<2;i++){audio.deck[i].gain=audio.deck[i].volume=audio.deck[i].pitch=1;for(int j=0;j<3;j++)audio.deck[i].eq[j]=1;}audio_unlock(&audio);message("Mixer ripristinato");}return;}
 if(browsing){if(y>=174&&y<198&&x<220){if(browser_root)browsing=0;else browser_parent();return;}if(y>=200&&y<541&&x>180&&x<840){int first=browser_selection>9?browser_selection-9:0;int n=first+(y-200)/31;if(n<browser_count){browser_selection=n;selection=n;browser_activate(n);}}else if(y<170||y>600)browsing=0;return;}
 for(int i=0;i<2;i++){
  int lx=x-i*661;
  if(lx>=15&&lx<=346&&y>=644&&y<=751){active=i;
   if(y<=671){if(lx<=65){audio_lock(&audio);audio.deck[i].fx_enabled=!audio.deck[i].fx_enabled;audio_unlock(&audio);}else if(lx>=302){audio_lock(&audio);audio_fx_reset(&audio.deck[i]);audio_unlock(&audio);}else if(lx>=73&&lx<=279){drag=14+i;drag_control(drag,x,y);}}
   else if(y>=678&&y<=740){int n=(lx-15)/83+(y>=710?4:0);if(n<8){audio_lock(&audio);audio_fx_toggle(&audio.deck[i],n);audio_unlock(&audio);}}
   return;
  }
 }
 if(y<19){if(x>995)running=0;else if(x>977)fullscreen();else if(x>957)SDL_MinimizeWindow(window);else if(x>899)config=1;else if(x>=618&&x<=680)cue_monitor(1);else if(x>=550&&x<618)cue_monitor(0);else if(x>=479&&x<=548){automix_toggle();}else if(x>=259&&x<=316){drag=12;drag_control(drag,x,y);}return;}
 if(((HANDHELD_ACTIVE&&!expanded&&y>=80&&y<=109)||((!HANDHELD_ACTIVE||expanded)&&y>=94&&y<=125))&&(x<350||x>675)){active=x<512?0:1;choose_file();return;}
 if(y>=352&&y<=390&&x>=371&&x<=655){drag=0;drag_control(drag,x,y);return;}
 if(y>=599&&y<=633&&x>=447&&x<=588){drag=1;drag_control(drag,x,y);return;}
 for(int i=0;i<2;i++){int dx=i*661,lx=x-dx;
 if(y>=135&&y<=328&&lx>=299&&lx<=348){active=i;drag=2+i;drag_control(drag,x,y);return;}
 if(lx>=273&&lx<=294&&y>=200&&y<=259){active=i;audio_lock(&audio);AudioDeck *d=&audio.deck[i];d->pitch=y<220?clamp(d->pitch-.01f,.5f,2):y<240?clamp(d->pitch+.01f,.5f,2):1;audio_unlock(&audio);return;}
 int vol=i?644:382;if(y>=152&&y<=335&&abs(x-vol)<23){active=i;drag=4+i;drag_control(drag,x,y);return;}
 int transport_top=HANDHELD_ACTIVE&&!expanded?552:410,transport_bottom=HANDHELD_ACTIVE&&!expanded?597:459;
 if(y>=transport_top&&y<=transport_bottom&&lx>=14&&lx<=350){active=i;if(lx<78)cue(shifted);else if(lx<146)stop_deck();else if(lx<214)toggle();else if(lx<282)sync_deck();else loop(decks[i].loop_beats?decks[i].loop_beats:4);return;}
 if(y>=582&&y<=632&&lx>=14&&lx<=345){active=i;if(lx<72)cue(shifted);else if(lx<142)stop_deck();else if(lx<213)toggle();else if(lx<278)sync_deck();else loop(1);return;}
 if(y>=437&&y<455&&lx>=16&&lx<340){active=i;audio_lock(&audio);audio.deck[i].pad_mode=(lx-16)/81;audio_unlock(&audio);return;}
 if(y>=456&&y<=570&&lx>=17&&lx<=338){active=i;int col=(lx-17)/81;if(col>3)col=3;pad(col+(y>=513?4:0),shifted);return;}
 int wave_top=HANDHELD_ACTIVE&&!expanded?524:378;
 if(y>=wave_top&&y<wave_top+22&&lx>=14&&lx<=345){active=i;audio_lock(&audio);AudioDeck *d=&audio.deck[i];if(d->track){d->loop=0;audio_seek(d,(lx-14)/331.*(d->track->frames-1));}audio_unlock(&audio);return;}

 }
 if(y>=180&&y<225&&x>=396&&x<636){panel_mode=(x-396)/80;if(panel_mode>2)panel_mode=2;video=panel_mode==2;return;}
 if(y>=225&&y<=328&&x>=422&&x<=604){
 if(panel_mode==0){if(y<253)loop(x<513?1:4);else if(y<292)jump(x<513?-4:4);else if(x<468)grid_adjust(-.1f,0);else if(x<512)grid_adjust(.1f,0);else if(x<556)grid_adjust(0,-1);else grid_adjust(0,1);}
 else if(panel_mode==1){
  if(y<246){active=x<513?0:1;}
  else if(y<274){drag=16;drag_control(drag,x,y);}
  else if(y<301){drag=17;drag_control(drag,x,y);}
  else{drag=18;drag_control(drag,x,y);}
 }else if(panel_mode==2){if(y<260){drag=25;drag_control(drag,x,y);}else if(y<285){drag=26;drag_control(drag,x,y);}}return;}

 if(y>=415&&y<=434&&x>=409&&x<=617){if(x<461)audio_lock(&audio),audio.deck[active].pad_mode=0,audio_unlock(&audio);else if(x<514)audio_lock(&audio),audio.deck[active].pad_mode=3,audio_unlock(&audio);else if(x<565)panel_mode=1;else{panel_mode=2;video=!video;}return;}
 if((HANDHELD_ACTIVE&&!expanded&&y>=462&&y<=552)||((!HANDHELD_ACTIVE||expanded)&&y>=496&&y<=595)){if(abs(x-443)<22)drag=6;else if(abs(x-512)<22)drag=7;else if(abs(x-583)<22)drag=8;else if(abs(x-382)<22)drag=4;else if(abs(x-644)<22)drag=5;if(drag>=0){drag_control(drag,x,y);return;}}
 if(y>=432&&y<=491){
 if(x>=365&&x<=400){active=0;audio_lock(&audio);audio.deck[0].fx_enabled=!audio.deck[0].fx_enabled;audio_unlock(&audio);}
 else if(x>=423&&x<=465){active=0;drag=10;drag_control(drag,x,y);}
 else if(x>=491&&x<=534){drag=13;drag_control(drag,x,y);}
 else if(x>=563&&x<=603){active=1;audio_lock(&audio);audio.deck[1].fx_enabled=!audio.deck[1].fx_enabled;audio_unlock(&audio);}
 else if(x>=620&&x<=665){active=1;drag=11;drag_control(drag,x,y);}
 return;}

 if(y>=126&&y<=149&&((x>=359&&x<=402)||(x>=624&&x<=665))){active=x<513?0:1;drag=9;drag_control(drag,x,y);}
 if(y>=647&&y<=671&&x>=418&&x<=603){active=1-active;return;}
 if(y>=748&&y<=766){if(x<143)choose_file();else if(x<270)record_toggle();else if(x<398)help=1;else if(x<526)config=1;else if(x<654){automix_toggle();}}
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
 *x=(float)px;*y=(float)py;
}

static float ease(float x){x=clamp(x,0,1);return x*x*(3-2*x);}
static void update(float dt){
 for(int i=0;i<2;i++){DeckUI *u=&decks[i];if(u->job&&SDL_AtomicGet(&u->job->done)){LoadJob *j=u->job;SDL_WaitThread(j->thread,NULL);u->job=NULL;if(j->result){queue_add(j->path);u->next=j->result;library_load_track(u->next,&u->next_cue,u->next_hot);u->changing=1;u->autoplay=j->autoplay;u->time=0;audio_lock(&audio);audio_scratch_end(&audio.deck[i]);audio.deck[i].playing=0;gestures[i].source=0;audio_unlock(&audio);}else{message(j->error);}free(j);}
 if(u->changing){float old=u->time;u->time+=dt;if(old<1.7f&&u->time>=1.7f){library_store_deck(i);Track *incoming=u->next;track_free(audio_install(&audio,i,incoming));u->next=NULL;audio_lock(&audio);audio.deck[i].cue=u->next_cue;memcpy(audio.deck[i].hot,u->next_hot,sizeof(u->next_hot));audio_unlock(&audio);}
 if(u->time>=3.2f){u->changing=0;audio_lock(&audio);audio.deck[i].playing=u->autoplay;audio_unlock(&audio);message("Brano pronto: PLAY/PAUSE, CUE, LOOP e PAD attivi");}}
 }
 if(picker_deck>=0){char p[4096];int state=picker_poll(p,sizeof(p));if(state){int i=picker_deck;picker_deck=-1;if(state==1)load(i,p);else if(state<0)message("Errore nel selettore file: trascina un MP3 o usa B");}}
 snapshot();
 if(automix){
  if(auto_target>=0){int target=auto_target,source=1-target;if(!view[target].track&&!decks[target].changing&&!decks[target].job){auto_target=-1;auto_fade_active=0;automix=0;message("Automix fermato: nessun brano pronto");}
   else if(view[target].track&&!decks[target].changing&&!decks[target].job){audio_lock(&audio);AudioDeck *src=&audio.deck[source],*dst=&audio.deck[target];double remaining=src->track&&src->pitch>0?fmax(0,(src->track->frames-src->position)/(DJ_RATE*src->pitch)):0;float bpm=src->track&&src->track->bpm>0?src->track->bpm*src->pitch:120;double phrase=16.*60./fmaxf(60,bpm);
    if(!auto_fade_active&&remaining<=phrase){float phase=0;if(src->track&&dst->track&&src->track->bpm>0&&dst->track->bpm>0){double sb=beat_frames(src),tb=beat_frames(dst);phase=fmod(fmax(0,src->position-src->track->beat),sb)/sb;dst->pitch=clamp(src->track->bpm*src->pitch/dst->track->bpm,.5f,2);audio_seek(dst,dst->cue+phase*tb);}else audio_seek(dst,dst->cue);dst->loop=0;dst->playing=1;auto_used[target]=1;automix_loading[target]=0;auto_to=target;auto_from=audio.cross;auto_duration=(float)fmax(.25,fmin(phrase,remaining));auto_elapsed=0;auto_fade_active=1;}
    if(auto_fade_active){auto_elapsed+=dt;float progress=ease(auto_elapsed/auto_duration);audio.cross=auto_from+(auto_to-auto_from)*progress;if(auto_elapsed>=auto_duration){src->playing=0;active=target;auto_used[source]=1;auto_target=-1;auto_fade_active=0;}}
    audio_unlock(&audio);}}
  else{int src=mix_cross<=.5f?0:1;if(!view[src].playing&&view[1-src].playing)src=1-src;View *v=&view[src];float bpm=v->track&&v->track->bpm>0?v->track->bpm*v->pitch:120;double phrase=16.*60./fmaxf(60,bpm),lead=phrase+8.;double remaining=v->track&&v->pitch>0?fmax(0,(v->track->frames-v->position)/(DJ_RATE*v->pitch)):INFINITY;
   if(v->track&&v->playing&&!v->loop&&remaining<lead){int target=1-src;if((!view[target].track||auto_used[target])&&!decks[target].job&&!decks[target].changing&&track_count){int next=selection%track_count;for(int k=0;k<track_count;k++){next=(selection+k+1)%track_count;if(strcmp(tracks[next],v->track->path))break;}selection=next;automix_loading[target]=1;load(target,tracks[next]);auto_used[target]=0;}
    if(view[target].track||decks[target].job||decks[target].changing){auto_target=target;auto_elapsed=0;auto_fade_active=0;audio_lock(&audio);audio.deck[target].playing=0;audio_unlock(&audio);}}
  }
 }
 if(recording.file){if(!recording_flush(&recording,&audio)||record_overflow){recording_stop(&recording,&audio);message("Registrazione interrotta: disco o buffer non disponibili");}}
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
 color(135,144,132,160);for(int k=0;k<=h;k+=9){SDL_RenderDrawLine(renderer,x-20,y+k,x-9,y+k);SDL_RenderDrawLine(renderer,x+9,y+k,x+20,y+k);}
 fill(x-5,y,10,h,18,23,20);int sy=y+(int)((1-clamp(value,0,1))*h);
 fill(x-18,sy-8,36,16,26,31,27);for(int k=-6;k<=6;k++){color(165-k*4,173-k*4,155-k*4,255);SDL_RenderDrawLine(renderer,x-16,sy+k,x+16,sy+k);}color(225,232,216,255);SDL_RenderDrawLine(renderer,x-15,sy,x+15,sy);
 if(caption)text(caption,x-21,y+h+4,white,1);
}
static void dial(int x,int y,int radius,float value,const char *caption,int enabled){
 for(int k=-radius;k<=radius;k++){int rx=(int)sqrtf(radius*radius-k*k);int shade=73-k*2;color(shade,shade+8,shade-5,255);SDL_RenderDrawLine(renderer,x-rx,y+k,x+rx,y+k);}
 float angle=2.35619449f+clamp(value,0,1)*4.71238898f;color(enabled?187:101,enabled?227:115,enabled?192:102,255);SDL_RenderDrawLine(renderer,x,y,x+cosf(angle)*(radius-2),y+sinf(angle)*(radius-2));
 if(caption)text(caption,x-23,y-radius-18,white,1);
}
static void horizontal_fader(int x0,int x1,int y,float value,const char *caption){
 color(128,139,125,180);for(int x=x0;x<=x1;x+=9){SDL_RenderDrawLine(renderer,x,y-18,x,y-7);SDL_RenderDrawLine(renderer,x,y+7,x,y+18);}
 fill(x0,y-4,x1-x0,8,17,23,20);int x=x0+(int)(clamp(value,0,1)*(x1-x0));fill(x-9,y-23,18,46,26,31,27);for(int k=-6;k<=6;k++){color(169-k*4,179-k*4,155-k*4,255);SDL_RenderDrawLine(renderer,x+k,y-20,x+k,y+20);}if(caption)text(caption,(x0+x1)/2-42,y+24,white,1);
}
static void draw_background(void){
 color(7,11,13,255);SDL_RenderClear(renderer);
 fill(8,8,1008,753,15,20,22);
 fill(13,14,998,72,8,13,16);
 fill(13,89,344,525,20,26,27);fill(667,89,344,525,20,26,27);
 fill(361,89,302,525,22,29,30);
 fill(13,620,998,126,12,17,19);
 color(48,66,61,255);SDL_Rect shell={8,8,1008,753};SDL_RenderDrawRect(renderer,&shell);
 SDL_RenderDrawLine(renderer,13,87,1011,87);SDL_RenderDrawLine(renderer,13,615,1011,615);
 SDL_RenderDrawLine(renderer,357,89,357,614);SDL_RenderDrawLine(renderer,666,89,666,614);
 color(30,42,41,255);for(int y=96;y<610;y+=24){SDL_RenderDrawLine(renderer,18,y,352,y);SDL_RenderDrawLine(renderer,672,y,1006,y);}
}

static void draw_deck(int i,SDL_Texture *disc,float dt){DeckUI *u=&decks[i];View *v=&view[i];int dx=i*661,visible=v->track!=NULL||(HANDHELD_ACTIVE&&!expanded);float offset=0,parked=v->track&&v->position>0?0:1,center_x,center_y,platter_size;platter_layout(i,&center_x,&center_y,&platter_size);float platter_scale=platter_size/194.f,arm_scale=HANDHELD_ACTIVE&&!expanded?.75f:platter_scale;
 if(u->changing){float t=u->time;parked=t<.6f?ease(t/.6f):t>2.5f?1-ease((t-2.5f)/.7f):1;if(t<.6f)visible=v->track!=NULL;else if(t<1.4f){visible=v->track!=NULL;offset=-440*ease((t-.6f)/.8f);}else if(t<1.7f)visible=0;else{visible=1;offset=-440*(1-ease((t-1.7f)/.8f));}}
 if(v->playing&&!v->scratching&&!u->changing){u->angle=fmodf(u->angle+200*v->pitch*dt,360);parked=0;}
 if(visible){float cy=center_y+offset;if(HANDHELD_ACTIVE){float sx,sy;SDL_RenderGetScale(renderer,&sx,&sy);SDL_RenderSetScale(renderer,1,1);int diameter=(int)lrintf(platter_size*handheld_scale_x);SDL_Rect r={(int)lrintf(center_x*handheld_scale_x)-diameter/2,(int)lrintf(cy*handheld_scale_y)-diameter/2,diameter,diameter};SDL_RenderCopyEx(renderer,disc,NULL,&r,u->angle,NULL,SDL_FLIP_NONE);SDL_RenderSetScale(renderer,sx,sy);}else{int size=(int)platter_size;SDL_Rect r={(int)center_x-size/2,(int)cy-size/2,size,size};SDL_RenderCopyEx(renderer,disc,NULL,&r,u->angle,NULL,SDL_FLIP_NONE);}draw_record_center(i,center_x,cy,platter_size,u->angle);}
 if(v->scratching)parked=0;
 if(u->changing)u->parked=parked;else u->parked+=(parked-u->parked)*fminf(1,dt*8);
 arm(i,u->parked,v->track?(float)(v->position/v->track->frames):0,arm_scale);
 int title_y=HANDHELD_ACTIVE&&!expanded?80:96;fill(15+dx,title_y,333,29,12,17,48);int load_pct=deck_load_progress(i);char load_label[96];if(load_pct==100)snprintf(load_label,sizeof(load_label),"INSERIMENTO DISCO 100%%");else if(load_pct>=0)snprintf(load_label,sizeof(load_label),"CARICAMENTO MP3 %d%%",load_pct);clipped(load_pct>=0?load_label:v->track?v->track->name:"CARICA MP3 - clic qui",19+dx,title_y+3,326,24,white,0);if(load_pct>=0){fill(19+dx,title_y+25,325,3,8,15,15);fill(19+dx,title_y+25,325*load_pct/100,3,74,220,145);}
 if(i==active){color(83,214,170,255);SDL_Rect r={13+dx,title_y-2,337,33};SDL_RenderDrawRect(renderer,&r);}
 char s[128];double seconds=v->position/DJ_RATE,duration=v->track?(double)v->track->frames/DJ_RATE:0;
 int info_y=HANDHELD_ACTIVE&&!expanded?500:353,wave_y=HANDHELD_ACTIVE&&!expanded?524:378,transport_y=HANDHELD_ACTIVE&&!expanded?552:410;
 fill(15+dx,info_y,286,21,22,31,33);snprintf(s,sizeof(s),"%02d:%02d / %02d:%02d  BPM %s",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60,v->track&&v->track->bpm>0?"":"--");
 if(v->track&&v->track->bpm>0)snprintf(s,sizeof(s),"%02d:%02d / %02d:%02d  ~%.1f BPM",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60,v->track->bpm*v->pitch);
 text(s,17+dx,info_y+2,white,1);waveform(v,14+dx,wave_y,331,20,0);
 button("CUE",14+dx,transport_y,64,45,0);button("STOP",82+dx,transport_y,64,45,!v->playing);button(v->playing?"PAUSE":"PLAY",150+dx,transport_y,64,45,v->playing);button("SYNC",218+dx,transport_y,64,45,0);snprintf(s,sizeof(s),"LOOP %d",u->loop_beats?u->loop_beats:4);button(s,286+dx,transport_y,64,45,v->loop);
 if(HANDHELD_ACTIVE&&!expanded)return;
 static const char *modes[]={"HOT CUE","PAD FX","BEAT JUMP","SAMPLER"};for(int m=0;m<4;m++)button(modes[m],17+dx+m*81,437,77,18,v->pad_mode==m);
 static const char *jumps[]={"-1 BEAT","-2 BEATS","-4 BEATS","-8 BEATS","+1 BEAT","+2 BEATS","+4 BEATS","+8 BEATS"};
 for(int p=0;p<8;p++){int on=0;if(v->pad_mode==0){snprintf(s,sizeof(s),"CUE %d%s",p+1,v->hot[p]>=0?" *":"");on=v->hot[p]>=0;}else if(v->pad_mode==1){snprintf(s,sizeof(s),"%s",fx_names[p]);on=v->effects[p]&&v->fx_enabled;}else if(v->pad_mode==2)snprintf(s,sizeof(s),"%s",jumps[p]);else{audio_lock(&audio);on=audio.sample[p].pcm!=NULL;audio_unlock(&audio);snprintf(s,sizeof(s),"SAMPLE %d%s",p+1,on?" *":"");}pad_button(s,21+dx+(p%4)*81,458+(p/4)*56,on);}
 button("CUE",15+dx,585,55,39,0);button("STOP",84+dx,585,55,39,!v->playing);button(v->playing?"PAUSE":"PLAY",153+dx,585,55,39,v->playing);button("SYNC",223+dx,585,52,39,0);button("LOOP 1",291+dx,585,54,39,v->loop&&u->loop_beats==1);
 slider(323+dx,143,173,clamp((v->pitch-.8f)/.4f,0,1),NULL);snprintf(s,sizeof(s),"%+.0f%%",(v->pitch-1)*100);fill(300+dx,info_y,48,20,22,31,33);text(s,302+dx,info_y+2,white,1);
 slider(i?644:382,160,167,v->volume,i?"VOL B":"VOL A");dial(i?632:369,137,9,v->gain/2,NULL,1);snprintf(s,sizeof(s),"%.1f",v->gain);clipped(s,i?644:381,130,26,18,white,1);
}
static void vita_layout(int i,float *cx,float *cy,float *diameter){
 *cx=i?784.f:176.f;*cy=expanded?143.f:190.f;*diameter=expanded?150.f:220.f;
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
 View *v=&view[i];DeckUI *u=&decks[i];float cx,cy,d;vita_layout(i,&cx,&cy,&d);int panel_x=i?634:8,panel_w=318;float radius=d*.5f;int info_y=expanded?229:312,wave_y=expanded?251:334,transport_y=expanded?272:356;
 SDL_Rect plate={(int)(cx-radius-7),(int)(cy-radius-7),(int)d+14,(int)d+14};SDL_RenderCopy(renderer,platter_base_texture,NULL,&plate);
 SDL_Rect vinyl={(int)(cx-radius),(int)(cy-radius),(int)d,(int)d};SDL_RenderCopyEx(renderer,disc,NULL,&vinyl,u->angle,NULL,SDL_FLIP_NONE);draw_record_center(i,cx,cy,d,u->angle);
 if(v->playing&&!v->scratching&&!u->changing)u->angle=fmodf(u->angle+200*v->pitch*dt,360.f);
 float arm_target=v->track&&!u->changing&&(v->playing||v->position>0||v->scratching);float step=fminf(1.f,dt*2.5f);u->arm_deploy=arm_target?fminf(1.f,u->arm_deploy+step):fmaxf(0.f,u->arm_deploy-step);
 draw_vita_arm(i,cx,cy,d,v->track?(float)(v->position/v->track->frames):0,u->arm_deploy);
 fill(panel_x+2,38,panel_w-4,29,9,16,27);int load_pct=deck_load_progress(i);char loading[64];if(load_pct==100)snprintf(loading,sizeof(loading),"INSERIMENTO DISCO 100%%");else if(load_pct>=0)snprintf(loading,sizeof(loading),"CARICAMENTO MP3 %d%%",load_pct);clipped(load_pct>=0?loading:v->track?v->track->name:"CARICA MP3",panel_x+8,40,panel_w-16,21,white,0);if(load_pct>=0){fill(panel_x+8,63,panel_w-16,3,7,12,13);fill(panel_x+8,63,(panel_w-16)*load_pct/100,3,70,221,143);}if(active==i){color(90,239,170,255);SDL_Rect edge={panel_x+1,37,panel_w-2,31};SDL_RenderDrawRect(renderer,&edge);}
 char label[128];double seconds=v->position/DJ_RATE,duration=v->track?(double)v->track->frames/DJ_RATE:0;if(v->track&&v->track->bpm>0)snprintf(label,sizeof(label),"%02d:%02d / %02d:%02d   BPM %.1f",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60,v->track->bpm*v->pitch);else snprintf(label,sizeof(label),"%02d:%02d / %02d:%02d   BPM --",(int)seconds/60,(int)seconds%60,(int)duration/60,(int)duration%60);fill(panel_x+6,info_y,panel_w-12,19,10,16,18);text(label,panel_x+10,info_y+1,white,1);
 waveform(v,panel_x+6,wave_y,panel_w-12,17,0);
 int bw=(panel_w-22)/5;const char *play=v->playing?"||":"PLAY";const char *names[5]={"CUE","STOP",play,"SYNC","LOOP"};for(int b=0;b<5;b++)button(names[b],panel_x+6+b*(bw+1),transport_y,bw,34,b==0?v->cue>0:b==2?v->playing:b==4?v->loop:0);
 if(expanded){static const char *modes[4]={"HOT","FX","JUMP","SAMP"};for(int m=0;m<4;m++)button(modes[m],panel_x+7+m*76,311,72,24,v->pad_mode==m);static const char *jumps[8]={"-1","-2","-4","-8","+1","+2","+4","+8"};static const int padcolors[4][3]={{29,113,78},{34,82,120},{124,94,39},{107,53,103}};for(int p=0;p<8;p++){char padname[24];int on=0;if(v->pad_mode==0){snprintf(padname,sizeof(padname),"CUE %d",p+1);on=v->hot[p]>=0;}else if(v->pad_mode==1){snprintf(padname,sizeof(padname),"%s",fx_names[p]);on=v->effects[p]&&v->fx_enabled;}else if(v->pad_mode==2)snprintf(padname,sizeof(padname),"%s BEAT",jumps[p]);else{snprintf(padname,sizeof(padname),"SAMPLE %d",p+1);audio_lock(&audio);on=audio.sample[p].pcm!=NULL;audio_unlock(&audio);}int px=panel_x+7+(p%4)*76,py=340+(p/4)*42;fill(px,py,70,38,padcolors[p%4][0],padcolors[p%4][1],padcolors[p%4][2]);color(on?193:101,on?255:151,on?218:128,255);SDL_Rect padbox={px,py,70,38};SDL_RenderDrawRect(renderer,&padbox);clipped(padname,px+3,py+10,64,20,white,1);}}
}
static void vita_mix_row(int row,const char *name,float value){int y=143+row*20,x=396,w=210;char percent[16];snprintf(percent,sizeof(percent),"%d%%",(int)lrintf(clamp(value,0,1)*100));text(name,347,y+2,white,1);fill(x,y+7,w,5,8,14,15);fill(x,y+7,(int)(w*clamp(value,0,1)),5,61,171,119);int knob=x+(int)(w*clamp(value,0,1));fill(knob-2,y+4,5,11,208,224,207);text(percent,574,y+2,white,1);}
static void vita_cue_row(int y,const char *name,float value){int x=396,w=210;char percent[16];snprintf(percent,sizeof(percent),"%d%%",(int)lrintf(clamp(value,0,1)*100));text(name,347,y+2,white,1);fill(x,y+7,w,4,8,14,15);fill(x,y+7,(int)(w*clamp(value,0,1)),4,61,171,119);text(percent,574,y+1,white,1);}
static void render_vita(SDL_Texture **discs,float dt){
 SDL_RenderSetViewport(renderer,NULL);SDL_RenderSetScale(renderer,1,1);color(7,11,13,255);SDL_RenderClear(renderer);
 int panel_bottom=expanded?445:428,bottom_top=panel_bottom+2;
 fill(8,5,944,534,15,21,22);fill(12,7,456,30,8,14,17);fill(492,7,456,30,8,14,17);
 fill(8,37,318,panel_bottom-37,18,25,26);fill(634,37,318,panel_bottom-37,18,25,26);fill(328,37,304,panel_bottom-37,21,28,29);fill(8,bottom_top,944,532-bottom_top,11,16,18);
 color(54,74,68,255);SDL_Rect outline={8,5,944,534};SDL_RenderDrawRect(renderer,&outline);SDL_Rect left={8,37,318,panel_bottom-37},right={634,37,318,panel_bottom-37},center={328,37,304,panel_bottom-37},bottom={8,bottom_top,944,532-bottom_top};SDL_RenderDrawRect(renderer,&left);SDL_RenderDrawRect(renderer,&right);SDL_RenderDrawRect(renderer,&center);SDL_RenderDrawRect(renderer,&bottom);
 waveform(&view[0],12,7,456,30,1);waveform(&view[1],492,7,456,30,1);
 draw_vita_deck(0,discs[0],dt);draw_vita_deck(1,discs[1],dt);
 char top_status[80];if(view[active].track&&view[active].track->bpm>0)snprintf(top_status,sizeof(top_status),"DECK %c  |  %.1f BPM  ·  TAP",active?'B':'A',view[active].track->bpm*view[active].pitch);else snprintf(top_status,sizeof(top_status),"DECK %c  |  TAP BPM",active?'B':'A');
 clipped(top_status,346,44,268,23,green,1);button("REC",347,72,62,28,recording.file!=NULL);button("AUTOMIX",412,72,63,28,automix);button("CUE A",478,72,63,28,audio.split_cue&&audio.cue_deck==0);button("CUE B",544,72,65,28,audio.split_cue&&audio.cue_deck==1);
 touch_button("CUES",340,101,68,30,panel_mode==0);touch_button("FX",410,101,68,30,panel_mode==1);touch_button("MIX",480,101,68,30,panel_mode==2);touch_button("VU",550,101,68,30,panel_mode==3);
 fill(340,137,280,88,15,21,22);
 if(panel_mode==0){button("LOOP 1",347,143,83,28,view[active].loop&&decks[active].loop_beats==1);button("LOOP 4",438,143,83,28,view[active].loop&&decks[active].loop_beats==4);button("JUMP -4",347,177,83,23,0);button("JUMP +4",438,177,83,23,0);button("BPM-",347,203,61,20,0);button("BPM+",412,203,61,20,0);button("GRID-",477,203,61,20,0);button("GRID+",542,203,61,20,0);}
 else if(panel_mode==1){button("DECK A",347,140,83,24,active==0);button("DECK B",438,140,83,24,active==1);text("FB",347,168,white,1);fill(374,171,232,5,11,17,18);fill(374,171,(int)(232*view[active].feedback/.8f),5,74,213,144);text("TIME",347,188,white,1);fill(374,191,232,5,11,17,18);fill(374,191,(int)(232*(view[active].delay_seconds-.04f)/.91f),5,74,213,144);text("FILTER",347,208,white,1);fill(397,211,209,5,11,17,18);fill(397,211,(int)(209*(view[active].filter+1)/2),5,74,213,144);}
 else if(panel_mode==2){vita_mix_row(0,"GAIN",view[active].gain/2);vita_mix_row(1,"PITCH",(view[active].pitch-.5f)/1.5f);vita_mix_row(2,"WET",view[active].wet);vita_mix_row(3,"MASTER",mix_master);}
 else{for(int j=0;j<20;j++){int h=(int)(5+30*view[active].peak*(.5f+.5f*sinf(decks[active].angle*.03f+j)));fill(348+j*13,184-h,8,h,45,142+j*4,177);}vita_cue_row(194,"CUE VOL",audio.cue_volume);vita_cue_row(211,"CUE MIX",audio.cue_mix);}
 horizontal_fader(353,607,244,mix_cross,"CROSSFADER");
 int sy=expanded?357:282,sh=expanded?62:57;slider(360,sy,sh,view[0].volume,"A");slider(414,sy,sh,view[active].eq[0]/2,"LOW");slider(468,sy,sh,view[active].eq[1]/2,"MID");slider(522,sy,sh,view[active].eq[2]/2,"HIGH");slider(576,sy,sh,view[1].volume,"B");
 int by=expanded?470:438;touch_button(expanded?"CHIUDI MIXER":"APRI MIXER",12,by,308,42,expanded);fill(326,by,308,42,17,24,26);color(58,78,70,255);SDL_Rect modebox={326,by,308,42};SDL_RenderDrawRect(renderer,&modebox);static const char *mode_names[]={"HOT CUE","PAD FX","BEAT JUMP","SAMPLER"};char mode_status[96];snprintf(mode_status,sizeof(mode_status),"DECK %c  |  %s",active?'B':'A',mode_names[view[active].pad_mode]);clipped(mode_status,340,by+12,280,20,green,1);touch_button("SCEGLI MP3",640,by,308,42,browsing);
 if(!expanded){text(active?"DECK B  |  L/R CAMBIA CANALE":"DECK A  |  L/R CAMBIA CANALE",350,by+48,green,1);}
 text(status_time>0?status:"START: PLAY   TRIANGOLO: FILE",350,expanded?518:by+66,white,1);
 if(browsing){fill(83,48,794,444,7,13,16);color(68,226,157,255);SDL_Rect box={83,48,794,444};SDL_RenderDrawRect(renderer,&box);text(active?"SELEZIONA MP3 - DECK B":"SELEZIONA MP3 - DECK A",103,61,green,0);char location[1024];snprintf(location,sizeof(location),"%s",browser_root?"MEMORIE DISPONIBILI":browser_path);clipped(location,103,87,750,22,white,1);int first=browser_selection>8?browser_selection-8:0;for(int j=first;j<browser_count&&j<first+10;j++){int row=j-first,y=116+row*32;if(j==browser_selection)fill(99,y,762,29,32,72,63);clipped(browser_entries[j].name,108,y+3,744,25,white,0);}text("SU/GIU: scorri   DESTRA/INVIO: apri o carica   SINISTRA: indietro",103,450,white,1);}
 if(help||config){fill(76,48,808,444,7,13,16);SDL_Rect box={76,48,808,444};color(75,230,165,255);SDL_RenderDrawRect(renderer,&box);text(help?"VITA DJ - COMANDI":"CONFIGURAZIONE MIXER",98,67,green,0);if(help){text("A: PLAY/PAUSA   B: STOP   X: CUE   Y: CARICA MP3",100,111,white,0);text("L/R: cambia deck   START: apri o chiudi il mixer",100,151,white,0);text("Trascina il disco o usa la levetta SX/DX per scratchare.",100,191,white,0);text("CUES: BPM-/+ regola il tempo, GRID-/+ allinea i beat.",100,231,white,0);text("CUE A/B: master sul canale L, anteprima sul canale R.",100,271,white,0);text("Con splitter stereo→2 mono separi casse e cuffie.",100,311,white,0);}else{text("Clicca fuori dal riquadro per chiudere.",100,111,white,0);}}
 SDL_RenderPresent(renderer);
}
static void drag_control_vita(int kind,int x,int y){
 int top=expanded?357:282,height=expanded?62:57;audio_lock(&audio);switch(kind){case 0:audio.cross=clamp((x-353)/254.f,0,1);automix=0;auto_target=-1;auto_fade_active=0;break;case 4:case 5:audio.deck[kind-4].volume=clamp((top+height-y)/(float)height,0,1);break;case 6:case 7:case 8:audio.deck[active].eq[kind-6]=clamp((top+height-y)/(float)height*2,0,2);break;case 16:audio.deck[active].feedback=clamp((x-374)/232.f*.8f,0,.8f);break;case 17:audio.deck[active].delay_seconds=clamp((x-374)/232.f*.91f+.04f,.04f,.95f);break;case 18:audio.deck[active].filter=clamp((x-397)/209.f*2-1,-1,1);break;case 19:audio.deck[active].gain=clamp((x-396)/210.f,0,1)*2;break;case 20:audio.deck[active].pitch=.5f+clamp((x-396)/210.f,0,1)*1.5f;break;case 21:audio.deck[active].wet=clamp((x-396)/210.f,0,1);break;case 22:audio.master=clamp((x-396)/210.f,0,1);break;case 23:audio.cue_volume=clamp((x-396)/210.f,0,1);break;case 24:audio.cue_mix=clamp((x-396)/210.f,0,1);break;default:break;}audio_unlock(&audio);
}
static void click_vita(int x,int y,int shifted){
 if(help||config){if(x<76||x>884||y<48||y>492){help=config=0;}return;}
 if(browsing){if(x<98||y<105||y>450){if(browser_root)browsing=0;else browser_parent();return;}int n=(browser_selection>8?browser_selection-8:0)+(y-116)/32;if(n>=0&&n<browser_count){browser_selection=n;selection=n;browser_activate(n);}return;}
 if(y>=37&&y<=63&&(x<326||x>634)){active=x<480?0:1;choose_file();return;}
 if(y>=7&&y<=37){int i=x<480?0:1;active=i;int left=i?492:12,right=i?948:468;audio_lock(&audio);AudioDeck *d=&audio.deck[i];if(d->track){d->loop=0;audio_seek(d,(x-left)/(float)(right-left)*(d->track->frames-1));}audio_unlock(&audio);return;}
 if(y>=42&&y<=67&&x>=340&&x<=620){tap_tempo();return;}
 if(y>=72&&y<=101&&x>=347&&x<609){if(x<412)record_toggle();else if(x<477)automix_toggle();else cue_monitor(x<543?0:1);return;}
 if(y>=101&&y<=132&&x>=340&&x<620){panel_mode=(x-340)/70;if(panel_mode>3)panel_mode=3;video=panel_mode==3;return;}
 if(y>=140&&y<=225&&x>=347&&x<=610){if(panel_mode==0){if(y<173)loop(x<434?1:4);else if(y<203)jump(x<434?-4:4);else if(x<412)grid_adjust(-.1f,0);else if(x<477)grid_adjust(.1f,0);else if(x<542)grid_adjust(0,-1);else grid_adjust(0,1);}else if(panel_mode==1){if(y<166){active=x<434?0:1;}else if(y<185){drag=16;drag_control_vita(drag,x,y);}else if(y<205){drag=17;drag_control_vita(drag,x,y);}else{drag=18;drag_control_vita(drag,x,y);}}else if(panel_mode==2){int row=(y-140)/21;if(row<0)row=0;if(row>3)row=3;drag=19+row;drag_control_vita(drag,x,y);}else if(y>=190){drag=y<210?23:24;drag_control_vita(drag,x,y);}return;}
 if(y>=234&&y<=259&&x>=350&&x<=610){drag=0;drag_control_vita(0,x,y);return;}
 int slider_y=expanded?357:282,slider_h=expanded?62:57;int slider_x[5]={360,414,468,522,576};if(y>=slider_y&&y<=slider_y+slider_h){for(int i=0;i<5;i++)if(abs(x-slider_x[i])<19){drag=i==0?4:i==4?5:5+i;active=i==0?0:i==4?1:active;drag_control_vita(drag,x,y);return;}}
 for(int i=0;i<2;i++){int left=i?634:8,right=left+318;int tr_y=expanded?272:356,info_y=expanded?229:312,wave_y=expanded?251:334;if(x>=left+6&&x<right-6&&y>=tr_y&&y<tr_y+34){active=i;int b=(x-(left+6))/((318-22)/5+1);if(b==0)cue(shifted);else if(b==1)stop_deck();else if(b==2)toggle();else if(b==3)sync_deck();else loop(decks[i].loop_beats?decks[i].loop_beats:4);return;}if(x>=left+6&&x<right-6&&y>=wave_y&&y<wave_y+18){active=i;audio_lock(&audio);AudioDeck *d=&audio.deck[i];if(d->track){d->loop=0;audio_seek(d,(x-(left+6))/(float)(318-12)*(d->track->frames-1));}audio_unlock(&audio);return;}(void)info_y;}
 if(expanded&&y>=311&&y<335){int i=x>480?1:0;active=i;audio_lock(&audio);audio.deck[i].pad_mode=clamp((x-(i?634:8)-7)/76,0,3);audio_unlock(&audio);return;}
 if(expanded&&y>=340&&y<424){int i=x>480?1:0,left=i?634:8;int col=(x-left-7)/76,row=(y-340)/42;if(col>=0&&col<4&&row>=0&&row<2){active=i;pad(col+row*4,shifted);return;}}
 int by=expanded?470:438;if(y>=by&&y<by+43){if(x<320)expanded=!expanded;else if(x>=638)browser_open();return;}
 if(x<80||y>500){if(browser_root)browsing=0;else browser_parent();}
}
static void render(SDL_Texture **discs,float dt){
 if(HANDHELD_ACTIVE){render_vita(discs,dt);return;}
 draw_background();
 for(int i=0;i<2;i++)draw_platter_base(i);
 waveform(&view[0],15,20,493,67,1);waveform(&view[1],518,20,492,67,1);
 draw_deck(0,discs[0],dt);draw_deck(1,discs[1],dt);
 text("VITA DJ",466,145,white,0);
 if(HANDHELD_ACTIVE){if(!expanded){touch_button("BPM",394,90,55,34,0);touch_button("SYNC",455,90,55,34,0);touch_button("HOT",516,90,55,34,0);touch_button("RUN",577,90,55,34,0);}touch_button("CUES",396,182,78,40,panel_mode==0);touch_button("FX",476,182,78,40,panel_mode==1);touch_button("VIDEO",556,182,78,40,panel_mode==2);if(expanded)touch_button("CHIUDI MIXER",421,96,184,34,0);}
 if(HANDHELD_ACTIVE&&!expanded){
  fill(423,223,180,105,24,30,29);
  if(panel_mode==0){button("LOOP 1",428,229,77,27,view[active].loop&&decks[active].loop_beats==1);button("LOOP 4",518,229,77,27,view[active].loop&&decks[active].loop_beats==4);button("JUMP -4",428,265,77,27,0);button("JUMP +4",518,265,77,27,0);button("SYNC",473,299,78,25,0);}
  else if(panel_mode==1){button("CAN A",426,225,84,20,active==0);button("CAN B",516,225,84,20,active==1);char f[40];snprintf(f,sizeof(f),"FEEDBACK %.0f%%",view[active].feedback*100);button(f,426,249,174,23,0);fill(430,269,(int)(166*view[active].feedback/.8f),2,92,215,161);snprintf(f,sizeof(f),"DELAY %.0f ms",view[active].delay_seconds*1000);button(f,426,277,174,23,view[active].delay_on);snprintf(f,sizeof(f),"FILTRO %+.0f%%",view[active].filter*100);button(f,426,305,174,21,view[active].filter!=0);}
  else{for(int j=0;j<16;j++){int h=(int)(12+48*view[active].peak*(.5f+.5f*sinf(decks[active].angle*.03f+j)));fill(430+j*10,326-h,7,h,40,130+j*6,180);}text("VISUALIZER AUDIO",432,230,white,1);}
  for(int i=0;i<2;i++){int x=i?610:411;fill(x-2,190,5,153,15,25,19);int height=(int)(clamp(view[i].peak,0,1)*149);fill(x-2,341-height,5,height,72,208,113);}
  horizontal_fader(382,644,375,mix_cross,"CROSSFADER");
  slider(382,462,80,view[0].volume,"VOL A");slider(443,462,80,view[active].eq[0]/2,"LOW");slider(512,462,80,view[active].eq[1]/2,"MID");slider(583,462,80,view[active].eq[2]/2,"HIGH");slider(644,462,80,view[1].volume,"VOL B");
  touch_button("APRI MIXER",15,620,315,62,0);touch_button("PAD / FX",354,620,329,62,0);touch_button("SCEGLI MP3",693,620,315,62,0);
  text(active?"DECK B - L/R PER CAMBIARE":"DECK A - L/R PER CAMBIARE",350,692,green,0);text(status_time>0?status:"START: ESPANDI   TRIANGOLO: FILE",350,722,white,1);
  if(browsing){fill(160,140,704,480,9,16,20);text(active?"SELEZIONA MP3 - DECK B":"SELEZIONA MP3 - DECK A",183,158,green,0);char location[1100];snprintf(location,sizeof(location),"%s",browser_root?"MEMORIE DISPONIBILI":browser_path);clipped(location,183,176,650,19,white,1);int first=browser_selection>9?browser_selection-9:0;for(int j=first;j<browser_count&&j<first+11;j++){int y=200+(j-first)*31;if(j==browser_selection)fill(180,y,660,29,33,76,68);char label[280];snprintf(label,sizeof(label),"%s",browser_entries[j].name);clipped(label,185,y+3,650,26,white,0);}text("SU/GIU: scorri  DESTRA/INVIO: apri o carica  SINISTRA: indietro",183,550,white,1);}
  SDL_RenderPresent(renderer);return;
 }
 if(!HANDHELD_ACTIVE) {button("CUES",422,193,57,25,panel_mode==0);button("FX",485,193,56,25,panel_mode==1);button("VIDEO",548,193,56,25,panel_mode==2);}
 fill(423,223,180,105,24,30,29);
 if(panel_mode==0){button("LOOP 1",428,229,77,27,view[active].loop&&decks[active].loop_beats==1);button("LOOP 4",518,229,77,27,view[active].loop&&decks[active].loop_beats==4);button("JUMP -4",428,265,77,27,0);button("JUMP +4",518,265,77,27,0);button("BPM-",424,299,42,25,0);button("BPM+",468,299,42,25,0);button("GRID-",512,299,42,25,0);button("GRID+",556,299,42,25,0);}
 else if(panel_mode==1){
 button("CAN A",426,225,84,20,active==0);button("CAN B",516,225,84,20,active==1);
 char s[40];snprintf(s,sizeof(s),"FEEDBACK %.0f%%",view[active].feedback*100);button(s,426,249,174,23,0);fill(430,269,(int)(166*view[active].feedback/.8f),2,92,215,161);
 snprintf(s,sizeof(s),"DELAY %.0f ms",view[active].delay_seconds*1000);button(s,426,277,174,23,view[active].delay_on);
 snprintf(s,sizeof(s),"FILTRO %+.0f%%",view[active].filter*100);button(s,426,305,174,21,view[active].filter!=0);
 }
 else{float p=view[active].peak;for(int j=0;j<16;j++){int height=(int)(12+40*p*(.5f+.5f*sinf(decks[active].angle*.03f+j)));fill(430+j*10,322-height,7,height,40,130+j*6,180);}text("VISUALIZER AUDIO",432,226,white,1);text("CUE VOL",426,244,white,1);fill(476,249,126,5,8,14,15);fill(476,249,(int)(126*audio.cue_volume),5,61,171,119);text("CUE MIX",426,267,white,1);fill(476,272,126,5,8,14,15);fill(476,272,(int)(126*audio.cue_mix),5,61,171,119);}
 for(int i=0;i<2;i++){int x=i?610:411;fill(x-2,190,5,153,15,25,19);int height=(int)(clamp(view[i].peak,0,1)*149);fill(x-2,341-height,5,height,72,208,113);}
 for(int j=0;j<3;j++)slider(j==0?443:j==1?512:583,497,80,view[active].eq[j]/2,j==0?"LOW":j==1?"MID":"HIGH");
 slider(382,497,80,view[0].volume,"VOL A");slider(644,497,80,view[1].volume,"VOL B");
 horizontal_fader(382,644,375,mix_cross,"CROSSFADER");horizontal_fader(455,580,615,mix_master,"MASTER");
 dial(382,459,10,view[0].fx_enabled,"A FX",view[0].fx_enabled);dial(443,459,10,view[0].wet,"A WET",1);dial(512,459,10,mix_master,"MASTER",1);dial(583,459,10,view[1].fx_enabled,"B FX",view[1].fx_enabled);dial(644,459,10,view[1].wet,"B WET",1);
 char vals[50];snprintf(vals,sizeof(vals),"%s",view[0].fx_enabled?"ON":"OFF");text(vals,370,474,white,1);snprintf(vals,sizeof(vals),"%.0f%%",view[0].wet*100);text(vals,430,474,white,1);snprintf(vals,sizeof(vals),"%.0f%%",mix_master*100);text(vals,499,474,white,1);text(view[1].fx_enabled?"ON":"OFF",570,474,white,1);snprintf(vals,sizeof(vals),"%.0f%%",view[1].wet*100);text(vals,631,474,white,1);
 button("AUTOMIX",480,1,67,17,automix);button("CUE A",550,1,62,17,audio.split_cue&&audio.cue_deck==0);button("CUE B",615,1,62,17,audio.split_cue&&audio.cue_deck==1);fill(259,1,56,14,21,30,21);fill(260,3,(int)(53*mix_peak),10,68,204,97);fill(260+(int)(52*mix_master),1,3,14,195,212,197);
 fill(488,486,16,94,18,25,21);fill(522,486,16,94,18,25,21);for(int i=0;i<2;i++){int h=(int)(clamp(view[i].peak,0,1)*90);fill(i?523:489,578-h,14,h,71,209,111);}
 for(int i=0;i<2;i++){
 int dx=i*661;View *v=&view[i];button(i?"B FX":"A FX",15+dx,648,50,24,v->fx_enabled);button("RESET",302+dx,648,45,24,0);
 fill(73+dx,653,206,12,16,25,22);fill(73+dx,653,(int)(206*v->wet),12,58,132,105);char wet[32];snprintf(wet,sizeof(wet),"DRY/WET %.0f%%",v->wet*100);text(wet,92+dx,650,white,1);
 for(int n=0;n<8;n++)button(fx_names[n],15+dx+(n%4)*83,678+(n/4)*32,80,27,v->fx_enabled&&v->effects[n]);
 }
 char eqtitle[40];snprintf(eqtitle,sizeof(eqtitle),"EQ CANALE %c",active?'B':'A');button(eqtitle,418,647,185,23,1);
 button("MP3 / L",25,748,116,20,picker_deck>=0);button("REC / R",153,748,116,20,recording.file!=NULL);button("AIUTO / F1",281,748,116,20,help);button("CONFIG / P",409,748,116,20,config);button("AUTOMIX / A",537,748,116,20,automix);
 if(HANDHELD_ACTIVE)button("NASCONDI X",690,724,142,40,0);
 fill(362,679,304,62,30,35,32);if(status_time>0)clipped(status,366,687,293,18,green,1);text("TAB: deck   SPAZIO: play",374,713,white,1);

 if(browsing){fill(160,140,704,480,9,16,20);text(active?"SELEZIONA MP3 - DECK B":"SELEZIONA MP3 - DECK A",183,158,green,0);char location[1100];snprintf(location,sizeof(location),"%s",browser_root?"MEMORIE DISPONIBILI":browser_path);clipped(location,183,176,650,19,white,1);int first=browser_selection>9?browser_selection-9:0;for(int j=first;j<browser_count&&j<first+11;j++){int y=200+(j-first)*31;if(j==browser_selection)fill(180,y,660,29,33,76,68);char label[280];snprintf(label,sizeof(label),"%s",browser_entries[j].name);clipped(label,185,y+3,650,26,white,0);}text("SU/GIU: scorri  DESTRA/INVIO: apri o carica  SINISTRA: indietro",183,550,white,1);}
 if(config){fill(170,155,684,463,10,20,23);text("CONFIGURAZIONE PC",195,179,green,0);char s[160];snprintf(s,sizeof(s),"Audio: %s - stereo %d Hz - PCM float",SDL_GetCurrentAudioDriver()?SDL_GetCurrentAudioDriver():"non disponibile",DJ_RATE);text(s,195,217,white,1);button("SCHERMO INTERO / F",195,275,625,33,0);button(recording.file?"FERMA E SALVA REGISTRAZIONE":"REGISTRA IL MIX IN WAV",195,325,625,33,recording.file!=NULL);button("SALVA VOLUMI, EQ E CROSSFADER",195,375,625,33,0);button("RIPRISTINA MIXER",195,425,625,33,0);text("Uscita audio: dispositivo predefinito del sistema.",195,489,white,1);text("Clic fuori dal pannello o ESC per chiudere.",195,570,white,1);}
 if(help){fill(100,112,824,545,9,18,23);text("VITA DJ - COMANDI PC",122,129,green,0);const char *lines[]={"L / clic sul titolo: selettore MP3 del PC. B: elenco music/.","TAB: cambia deck. Spazio: play/pausa. S: stop e torna a zero.","C: torna al cue e pausa. SHIFT+C: imposta cue nella posizione attuale.","1-8: pad. SHIFT+pad: riscrive cue/campione; in PAD FX azzera effetti.","M / intestazioni colorate: Hot Cue, Pad FX, Beat Jump, Sampler.","O: loop 4 beat. LOOP: 1/4 beat. Frecce: salto 4 beat.","Y / SYNC: tempo/fase. T: tap tempo. Ctrl+frecce: correggi beatgrid.","SU/GIU: pitch +/-1%. Trascina pitch, volumi, EQ e crossfader.","Waveform: cerca nel brano. Trascina i piatti (mouse/touch): SCRATCH.","Levette analogiche: SX controlla A, DX controlla B; centro = rilascio.","FX indipendenti A/B: delay, filtri, drive, crush, tremolo, flanger, reverb.","R: registra WAV. A: automix a frase. P: config. F: schermo intero.","CUE A/B: master mono a sinistra, deck in cuffia mono a destra.","Per separare fisicamente usa uno splitter stereo→2 mono; V è visualizer.","La registrazione salva il master stereo, senza includere il cue."};for(int i=0;i<15;i++)text(lines[i],122,173+i*29,white,1);}
 SDL_RenderPresent(renderer);
}
int main(int argc,char **argv){
 int width=1024,height=769;const char *dir="music";
 for(int i=1;i<argc;i++){
  if(!strcmp(argv[i],"--vita-window"))handheld_preview=1;
  else if(!strcmp(argv[i],"--smoke"))smoke=1;
  else if(argv[i][0]!='-')dir=argv[i];
 }
#ifdef __PSP__
 width=480;height=272;dir="ms0:/MUSIC";
#elif defined(__vita__)
 width=960;height=544;asset_root="app0:/assets";dir="ux0:/data/vitadj/music";
#endif
#if !HANDHELD_UI
 if(handheld_preview){width=960;height=544;dir="music";}
#endif
 expanded=!HANDHELD_ACTIVE;
 const char *asset_override=getenv("VITADJ_ASSET_ROOT");if(asset_override&&*asset_override)asset_root=asset_override;
 handheld_scale_x=(float)width/W;handheld_scale_y=(float)height/H;
 if(smoke&&getenv("VITADJ_PREVIEW_EXPANDED"))expanded=1;
 SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS,"0");
 if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER|SDL_INIT_TIMER)||TTF_Init()){fprintf(stderr,"SDL init failed: %s\n",SDL_GetError());return 1;}
#if HANDHELD_UI
 window=SDL_CreateWindow("Vita DJ",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_FULLSCREEN|SDL_WINDOW_BORDERLESS);
#else
 window=SDL_CreateWindow(handheld_preview?"Vita DJ - anteprima PS Vita (960x544)":"Vita DJ - 0.3",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,handheld_preview?SDL_WINDOW_BORDERLESS:SDL_WINDOW_RESIZABLE);
#endif
 if(!window)return 1;
 SDL_ShowWindow(window);SDL_RaiseWindow(window);
 renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);if(!renderer)return 1;
#if HANDHELD_UI
 SDL_RenderSetScale(renderer,(float)width/W,(float)height/H);
#else
 if(handheld_preview)SDL_RenderSetScale(renderer,(float)width/W,(float)height/H);else SDL_RenderSetLogicalSize(renderer,W,H);
#endif
 SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
 char p[512];snprintf(p,sizeof(p),"%s/font.ttf",asset_root);
#ifdef __PSP__
 font=TTF_OpenFont(p,28);small=TTF_OpenFont(p,23);
#elif defined(__vita__)
 font=TTF_OpenFont(p,22);small=TTF_OpenFont(p,18);
#else
 font=TTF_OpenFont(p,handheld_preview?22:16);small=TTF_OpenFont(p,handheld_preview?18:13);
#endif
 SDL_Texture *discs[2]={texture("disc0.bmp",1),texture("disc1.bmp",1)};platter_base_texture=make_platter_base();
 if(!font||!small||!discs[0]||!discs[1]||!platter_base_texture){fprintf(stderr,"Assets mancanti\n");return 1;}
 if(!audio_init(&audio,NULL)){fprintf(stderr,"Audio: %s\n",SDL_GetError());message("Audio non disponibile: controlla l'uscita del sistema");}
 audio_lock(&audio);restore_settings();audio_unlock(&audio);browser_state_load();scan(dir);decks[0].parked=decks[1].parked=1;for(int i=0;i<2;i++)for(int j=0;j<8;j++)decks[i].next_hot[j]=-1;
 SDL_GameController *controller=NULL;for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_IsGameController(i)){controller=SDL_GameControllerOpen(i);break;}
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
 else if(e.type==SDL_FINGERDOWN||e.type==SDL_FINGERMOTION||e.type==SDL_FINGERUP){float x,y;touch_coordinates(&e.tfinger,&x,&y);if(e.type==SDL_FINGERDOWN)pointer_down(x,y,2,e.tfinger.touchId,e.tfinger.fingerId,0);else if(e.type==SDL_FINGERMOTION)pointer_move(x,y,2,e.tfinger.touchId,e.tfinger.fingerId);else pointer_up(2,e.tfinger.touchId,e.tfinger.fingerId);}
 else if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_FOCUS_LOST)release_pointers();
 else if(e.type==SDL_MOUSEWHEEL){audio_lock(&audio);audio.deck[active].pitch=clamp(audio.deck[active].pitch+e.wheel.y*.005f,.5f,2);audio_unlock(&audio);}
 else if(e.type==SDL_CONTROLLERAXISMOTION){if(e.caxis.axis==SDL_CONTROLLER_AXIS_LEFTX)controller_stick_axis(0,0,e.caxis.value);else if(e.caxis.axis==SDL_CONTROLLER_AXIS_LEFTY)controller_stick_axis(0,1,e.caxis.value);else if(e.caxis.axis==SDL_CONTROLLER_AXIS_RIGHTX)controller_stick_axis(1,0,e.caxis.value);else if(e.caxis.axis==SDL_CONTROLLER_AXIS_RIGHTY)controller_stick_axis(1,1,e.caxis.value);}
 else if(e.type==SDL_CONTROLLERBUTTONDOWN){switch(e.cbutton.button){case SDL_CONTROLLER_BUTTON_A:action(browsing?SDLK_RETURN:SDLK_SPACE,0);break;case SDL_CONTROLLER_BUTTON_B:action(browsing?(browser_root?SDLK_ESCAPE:SDLK_LEFT):SDLK_ESCAPE,0);break;case SDL_CONTROLLER_BUTTON_X:action(browsing?SDLK_q:SDLK_s,0);break;case SDL_CONTROLLER_BUTTON_Y:action(SDLK_l,0);break;case SDL_CONTROLLER_BUTTON_START:action(SDLK_x,0);break;case SDL_CONTROLLER_BUTTON_DPAD_UP:action(SDLK_UP,0);break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:action(SDLK_DOWN,0);break;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:action(SDLK_LEFT,0);break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:action(SDLK_RIGHT,0);break;case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:action(SDLK_TAB,0);break;default:break;}}
 }
 Uint32 now=SDL_GetTicks();float dt=(now-previous)/1000.f;previous=now;dt=fminf(dt,.1f);if(smoke)dt=1.f/60.f;update(dt);render(discs,dt);
 if(smoke&&frames==239){SDL_Surface *shot=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);if(shot){SDL_RenderReadPixels(renderer,NULL,shot->format->format,shot->pixels,shot->pitch);SDL_SaveBMP(shot,"build/preview.bmp");SDL_FreeSurface(shot);}}
 if(smoke&&++frames>=240){if(decks[0].changing||!view[0].track||!view[0].playing){fprintf(stderr,"Animation smoke failed\n");return 2;}puts("Animation smoke passed");running=0;}
 SDL_Delay(1);
 }
 picker_close();recording_stop(&recording,&audio);
 for(int i=0;i<2;i++){if(decks[i].job){SDL_WaitThread(decks[i].job->thread,NULL);track_free(decks[i].job->result);free(decks[i].job);}track_free(decks[i].next);library_store_deck(i);}
 audio_close(&audio);if(controller)SDL_GameControllerClose(controller);SDL_DestroyTexture(platter_base_texture);for(int i=0;i<2;i++){SDL_DestroyTexture(discs[i]);if(decks[i].cover_texture)SDL_DestroyTexture(decks[i].cover_texture);}TTF_CloseFont(font);TTF_CloseFont(small);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);TTF_Quit();SDL_Quit();return 0;
}
