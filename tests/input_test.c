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
 active=0;pointer_down(644,270,2,10,404,0);assert(active==1&&audio.deck[0].volume==1&&audio.deck[1].volume<.5f);pointer_move(644,190,2,10,404);assert(audio.deck[1].volume>.8f);pointer_up(2,10,404);
 click(221,721,0);assert(audio.deck[0].fx&DJ_FX_FLANGER);assert(!(audio.deck[1].fx&DJ_FX_FLANGER));click(965,721,0);assert(audio.deck[1].fx&DJ_FX_REVERB);assert(!(audio.deck[0].fx&DJ_FX_REVERB));
 click(90,655,0);assert(audio.deck[0].wet<.15f);click(930,655,0);assert(audio.deck[1].wet>.9f);
 audio.deck[0].playing=0;audio_seek(&audio.deck[0],DJ_RATE);snapshot();pointer_down(124,234,1,0,0,0);pointer_move(90,234,1,0,0);assert(audio.deck[0].scratch_target<DJ_RATE);pointer_up(1,0,0);assert(!audio.deck[0].playing&&!audio.deck[0].scratching);
 SDL_TouchFingerEvent event={0};event.x=event.y=.5f;float x,y;touch_coordinates(&event,&x,&y);assert(fabsf(x-512)<1&&fabsf(y-384)<1);
 SDL_SetWindowSize(window,960,544);SDL_RenderSetLogicalSize(renderer,W,H);event.x=124.f/W;event.y=234.f/H;touch_coordinates(&event,&x,&y);assert(fabsf(x-124)<.01f&&fabsf(y-234)<.01f);
 handheld_preview=1;expanded=0;audio.deck[0].playing=audio.deck[1].playing=1;
 pointer_down(176,190,2,20,501,0);pointer_down(784,190,2,20,502,0);assert(audio.deck[0].scratching&&audio.deck[1].scratching);
 pointer_move(180,190,2,20,501);pointer_move(780,190,2,20,502);pointer_up(2,20,501);pointer_up(2,20,502);assert(!audio.deck[0].scratching&&!audio.deck[1].scratching);
 audio.deck[0].playing=0;pointer_down(150,360,2,21,503,0);assert(audio.deck[0].playing);pointer_up(2,21,503);
 pointer_down(480,244,2,21,504,0);assert(fabsf(audio.cross-.5f)<.01f);pointer_move(600,244,2,21,504);assert(audio.cross>.9f);pointer_up(2,21,504);
 pointer_down(100,450,2,21,505,0);assert(expanded);pointer_up(2,21,505);handheld_preview=0;
 handheld_preview=1;active=0;panel_mode=0;click_vita(515,115,0);assert(panel_mode==2);click_vita(600,151,0);assert(audio.deck[0].gain>1.8f);click_vita(400,172,0);assert(audio.deck[0].pitch<.6f);
 panel_mode=0;audio.deck[0].track->bpm=120;audio.deck[0].track->beat=0;click_vita(350,210,0);assert(fabsf(audio.deck[0].track->bpm-119.9f)<.02f);click_vita(555,210,0);assert(audio.deck[0].track->beat>0);click_vita(580,115,0);assert(panel_mode==3);click_vita(600,197,0);assert(audio.cue_volume>.9f);click_vita(400,216,0);assert(audio.cue_mix<.1f);
 audio.cross=0;audio.deck[0].position=audio.deck[0].track->frames-DJ_RATE;audio.deck[0].playing=1;audio.deck[1].playing=0;snapshot();automix=1;auto_target=1;auto_fade_active=0;
 for(int i=0;i<8;i++){update(.25f);}assert(!automix||auto_target<0);assert(audio.cross>.99f);assert(!audio.deck[0].playing&&audio.deck[1].playing&&active==1);automix_stop();active=0;expanded=0;controller_stick_axis(0,0,12000);assert(audio.deck[0].scratching);controller_stick_axis(0,1,12000);assert(audio.deck[0].scratch_target!=audio.deck[0].position);controller_stick_axis(0,0,0);controller_stick_axis(0,1,0);assert(!audio.deck[0].scratching);handheld_preview=0;
 audio.deck[0].track->bpm=123.4f;audio.deck[0].track->beat=200;audio.deck[0].cue=400;audio.deck[0].hot[2]=800;library_store_deck(0);audio.deck[0].track->bpm=100;audio.deck[0].cue=0;audio.deck[0].hot[2]=-1;double saved_cue,saved_hot[8];library_load_track(audio.deck[0].track,&saved_cue,saved_hot);assert(fabsf(audio.deck[0].track->bpm-123.4f)<.02f&&saved_cue==400&&saved_hot[2]==800);remove("vitadj-library.tsv");
 queue_add(argv[1]);int queue_count=track_count;queue_add(argv[1]);assert(track_count==queue_count);queue_add(argv[2]);assert(track_count==queue_count+1);
 audio_close(&audio);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();puts("Input tests passed: per-track BPM/cue persistence, queue, analog and touch scratch, cue output controls");return 0;
}
