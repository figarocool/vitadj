#define main vitadj_program_main
#include "../src/main.c"
#undef main
#include <assert.h>
int main(int argc,char **argv){
 assert(argc==4);assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO)==0);window=SDL_CreateWindow("test",0,0,1024,769,0);assert(window);renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);assert(renderer);SDL_RenderSetLogicalSize(renderer,W,H);
 char cover_error[256];Track *cover_track=track_decode(argv[3],cover_error,sizeof(cover_error));assert(cover_track&&cover_track->cover_size>4);SDL_Texture *cover_texture=make_cover_texture(cover_track);assert(cover_texture);SDL_DestroyTexture(cover_texture);track_free(cover_track);
 assert(audio_init(&audio,NULL));SDL_PauseAudioDevice(audio.device,1);char error[256];Track *a=track_decode(argv[1],error,sizeof(error)),*b=track_decode(argv[2],error,sizeof(error));assert(a&&b);audio_install(&audio,0,a);audio_install(&audio,1,b);audio.deck[0].position=audio.deck[1].position=DJ_RATE;audio.deck[0].playing=audio.deck[1].playing=1;snapshot();
 pointer_down(124,164,2,10,101,0);pointer_down(785,164,2,10,202,0);assert(audio.deck[0].scratching&&audio.deck[1].scratching);
 pointer_move(60,180,2,10,101);assert(audio.deck[0].scratch_target<DJ_RATE&&audio.deck[1].scratch_target==DJ_RATE);
 pointer_move(855,234,2,10,202);assert(audio.deck[1].scratch_target>DJ_RATE);pointer_up(2,10,303);assert(audio.deck[0].scratching&&audio.deck[1].scratching);
 pointer_up(2,10,101);assert(!audio.deck[0].scratching&&audio.deck[1].scratching);release_pointers();assert(!audio.deck[1].scratching);
 active=0;pointer_down(642,270,2,10,404,0);assert(active==1&&audio.deck[0].volume==1&&audio.deck[1].volume<.5f);pointer_move(642,190,2,10,404);assert(audio.deck[1].volume>.8f);pointer_up(2,10,404);
 click(221,721,0);assert(audio.deck[0].fx&DJ_FX_FLANGER);assert(!(audio.deck[1].fx&DJ_FX_FLANGER));click(965,721,0);assert(audio.deck[1].fx&DJ_FX_REVERB);assert(!(audio.deck[0].fx&DJ_FX_REVERB));
 click(90,638,0);assert(audio.deck[0].wet<.15f);click(930,638,0);assert(audio.deck[1].wet>.9f);
 audio.deck[0].playing=0;audio_seek(&audio.deck[0],DJ_RATE);snapshot();pointer_down(124,234,1,0,0,0);pointer_move(90,234,1,0,0);assert(audio.deck[0].scratch_target<DJ_RATE);pointer_up(1,0,0);assert(!audio.deck[0].playing&&!audio.deck[0].scratching);
 SDL_TouchFingerEvent event={0};event.x=event.y=.5f;float x,y;touch_coordinates(&event,&x,&y);assert(fabsf(x-512)<1&&fabsf(y-384)<1);
 SDL_SetWindowSize(window,960,544);SDL_RenderSetLogicalSize(renderer,W,H);event.x=124.f/W;event.y=234.f/H;touch_coordinates(&event,&x,&y);assert(fabsf(x-124)<.01f&&fabsf(y-234)<.01f);
 handheld_preview=1;expanded=0;audio.deck[0].playing=audio.deck[1].playing=1;
 pointer_down(176,190,2,20,501,0);pointer_down(784,190,2,20,502,0);assert(audio.deck[0].scratching&&audio.deck[1].scratching);
 pointer_move(180,190,2,20,501);pointer_move(780,190,2,20,502);pointer_up(2,20,501);pointer_up(2,20,502);assert(!audio.deck[0].scratching&&!audio.deck[1].scratching);
 audio.deck[0].playing=0;pointer_down(167,400,2,21,503,0);assert(audio.deck[0].playing);pointer_up(2,21,503);
 pointer_down(480,391,2,21,504,0);assert(fabsf(audio.cross-.5f)<.01f);pointer_move(590,391,2,21,504);assert(audio.cross>.9f);pointer_up(2,21,504);
 pointer_down(100,460,2,21,505,0);assert(expanded);pointer_up(2,21,505);handheld_preview=0;
 handheld_preview=1;active=0;panel_mode=0;click_vita(515,115,0);assert(panel_mode==2);click_vita(560,151,0);assert(audio.deck[0].gain>1.8f);drag=-1;click_vita(30,190,0);assert(audio.deck[0].pitch<.85f);click_vita(30,212,0);assert(audio.deck[0].pitch==1);
 panel_mode=0;audio.deck[0].track->bpm=120;audio.deck[0].track->beat=0;click_vita(360,210,0);assert(fabsf(audio.deck[0].track->bpm-119.9f)<.02f);click_vita(590,210,0);assert(audio.deck[0].track->beat>0);click_vita(580,115,0);assert(panel_mode==3);click_vita(560,197,0);assert(audio.cue_volume>.9f);click_vita(416,216,0);assert(audio.cue_mix<.1f);
 audio.cross=0;audio.deck[0].position=audio.deck[0].track->frames-DJ_RATE;audio.deck[0].playing=1;audio.deck[1].playing=0;snapshot();automix=1;auto_target=1;auto_fade_active=0;
 for(int i=0;i<8;i++){update(.25f);}assert(!auto_fade_active);assert(audio.cross>.99f);assert(!audio.deck[0].playing&&audio.deck[1].playing&&active==1);automix_stop();active=0;expanded=0;controller_stick_axis(0,0,12000);assert(audio.deck[0].scratching);controller_stick_axis(0,1,12000);assert(audio.deck[0].scratch_target!=audio.deck[0].position);controller_stick_axis(0,0,0);controller_stick_axis(0,1,0);assert(!audio.deck[0].scratching);handheld_preview=0;
 audio.deck[0].track->bpm=123.4f;audio.deck[0].track->beat=200;audio.deck[0].cue=400;audio.deck[0].hot[2]=800;library_store_deck(0);audio.deck[0].track->bpm=100;audio.deck[0].cue=0;audio.deck[0].hot[2]=-1;double saved_cue,saved_hot[8];library_load_track(audio.deck[0].track,&saved_cue,saved_hot);assert(fabsf(audio.deck[0].track->bpm-123.4f)<.02f&&saved_cue==400&&saved_hot[2]==800);remove("vitadj-library.tsv");
 queue_add(argv[1]);int queue_count=track_count;queue_add(argv[1]);assert(track_count==queue_count);queue_add(argv[2]);assert(track_count==queue_count+1);
 /* Nessun tasto deve coprirne un altro, ne' uscire dallo schermo: vista PC, console chiusa e console aperta. */
 for(int vista=0;vista<3;vista++){SDL_Rect r[96];int n=0,w=vista?960:1024,h=vista?544:769;expanded=vista==2;
  for(int i=0;i<2;i++){for(int k=0;k<5;k++)r[n++]=cell(vista?v_transport(i):pc_transport(i),5,k);
   if(!vista){r[n++]=pc_percent(i);r[n++]=pc_row(i,378,20);for(int k=0;k<4;k++){r[n++]=cell(pc_modes(i),4,k);for(int q=0;q<2;q++){r[n++]=cell(pc_pads(i,q),4,k);r[n++]=cell(pc_effects(i,q),4,k);}}for(int k=0;k<3;k++)r[n++]=(SDL_Rect){pc_eq_x[i][k]-18,PC_EQ_Y-8,36,PC_EQ_H+16};r[n++]=(SDL_Rect){(i?642:382)-18,PC_VOL_Y-8,36,PC_VOL_H+16};}
   else{r[n++]=v_title(i);r[n++]=v_wave(i);r[n++]=v_percent(i);r[n++]=(SDL_Rect){v_pitch_x(i)-18,v_pitch_y()-8,36,v_pitch_h()+16};float cx,cy,d;vita_layout(i,&cx,&cy,&d);r[n++]=(SDL_Rect){(int)(cx-d/2),(int)(cy-d/2),(int)d,(int)d};if(expanded)for(int k=0;k<4;k++){r[n++]=cell(v_modes(i),4,k);for(int q=0;q<2;q++)r[n++]=cell(v_pads(i,q),4,k);}}}
  if(!vista){for(int k=0;k<7;k++)r[n++]=cell(pc_bar(),7,k);for(int k=0;k<3;k++)r[n++]=cell(pc_tabs(),3,k);for(int q=0;q<4;q++)for(int k=0;k<2;k++)r[n++]=cell(pc_tool(q),2,k);r[n++]=(SDL_Rect){494,PC_EQ_Y-8,36,PC_EQ_H+16};r[n++]=(SDL_Rect){PC_CROSS_X0-9,PC_CROSS_Y-23,PC_CROSS_X1-PC_CROSS_X0+18,46};}
  else{for(int k=0;k<3;k++)r[n++]=v_bottom(k);for(int k=0;k<4;k++){r[n++]=cell(v_center(68,30),4,k);r[n++]=cell(v_center(102,30),4,k);r[n++]=cell(v_center(140,43),4,k);r[n++]=cell(v_center(186,43),4,k);}for(int k=0;k<5;k++)r[n++]=(SDL_Rect){v_fader_x[k]-18,V_EQ_Y-8,36,V_EQ_H+16};r[n++]=(SDL_Rect){V_CROSS_X0-9,V_CROSS_Y-23,V_CROSS_X1-V_CROSS_X0+18,46};}
  assert(n<96);for(int a=0;a<n;a++){assert(r[a].x>=0&&r[a].y>=0&&r[a].x+r[a].w<=w&&r[a].y+r[a].h<=h);for(int b=a+1;b<n;b++)if(SDL_HasIntersection(&r[a],&r[b])){fprintf(stderr,"vista %d: %d,%d %dx%d copre %d,%d %dx%d\n",vista,r[a].x,r[a].y,r[a].w,r[a].h,r[b].x,r[b].y,r[b].w,r[b].h);assert(0);}}
 }
 /* Ogni tasto del mixer risponde nel punto in cui e' disegnato, chiuso o aperto. */
 handheld_preview=1;running=1;for(expanded=0;expanded<2;expanded++)for(int i=0;i<2;i++){SDL_Rect c=cell(v_transport(i),5,2);int prima=audio.deck[i].playing;click_vita(c.x+c.w/2,c.y+c.h/2,0);assert(audio.deck[i].playing!=prima&&active==i);click_vita(c.x+c.w/2,c.y+c.h/2,0);}
 handheld_preview=0;expanded=1;assert(running);
 audio_close(&audio);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();puts("Input tests passed: per-track BPM/cue persistence, queue, analog and touch scratch, cue output controls, layout without overlaps");return 0;
}
