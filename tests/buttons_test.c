/* Preme davvero ogni tasto della vista Vita e guarda se cambia quello che deve. */
#define main vitadj_main
#include "../src/main.c"
#undef main
static int male,fatti;
static void vedi(const char*n,int ok){fatti++;if(!ok){male++;printf("NON VA: %s\n",n);}}
static Track *falso(int i){Track*t=calloc(1,sizeof*t);t->frames=DJ_RATE*200;t->pcm=calloc(t->frames*2,2);for(size_t k=0;k<t->frames*2;k++)t->pcm[k]=(int16_t)(9000*sin(k*.03));t->bpm=i?126:124;t->beat=1000;snprintf(t->path,1024,"/x%d.mp3",i);snprintf(t->name,256,"x%d.mp3",i);return t;}
static void zero(void){for(int i=0;i<2;i++){AudioDeck*d=&audio.deck[i];d->playing=d->loop=d->scratching=0;d->position=DJ_RATE*60;d->cue=0;for(int k=0;k<8;k++)d->hot[k]=-1;audio_fx_reset(d);d->fx_enabled=1;d->pad_mode=0;d->pitch=d->gain=d->volume=1;for(int k=0;k<3;k++)d->eq[k]=1;d->track->bpm=i?126:124;d->track->beat=1000;d->wet=.5f;d->sweep=0;d->kill=d->keylock=d->echo_out=0;}audio.cross=.5f;audio.master=.8f;audio.split_cue=0;automix_stop();help=config=browsing=0;panel_mode=0;expanded=1;active=0;decks[0].loop_beats=decks[1].loop_beats=0;drag=-1;snapshot();}
static void toc(SDL_Rect r){click_vita(r.x+r.w/2,r.y+r.h/2,0);drag=-1;snapshot();}
#define D(i) audio.deck[i]
int main(void){SDL_Init(SDL_INIT_AUDIO);if(!audio_init(&audio,NULL))return 1;SDL_PauseAudioDevice(audio.device,1);handheld_preview=1;char n[90];for(int i=0;i<2;i++)audio_install(&audio,i,falso(i));
 for(int i=0;i<2;i++){char c=i?'B':'A';double p;
  zero();toc(cell(v_transport(i),5,2));snprintf(n,90,"PLAY %c",c);vedi(n,D(i).playing);toc(cell(v_transport(i),5,2));vedi("PAUSE",!D(i).playing);
  zero();D(i).playing=1;toc(cell(v_transport(i),5,1));vedi("STOP",!D(i).playing&&D(i).position==0);
  zero();toc(cell(v_transport(i),5,0));vedi("CUE fissa",D(i).cue>0);D(i).position+=99999;D(i).playing=1;toc(cell(v_transport(i),5,0));vedi("CUE torna",!D(i).playing&&D(i).position==D(i).cue);
  zero();toc(cell(v_transport(i),5,3));vedi("SYNC",fabs(D(i).pitch-1)>.001);
  zero();toc(cell(v_transport(i),5,4));vedi("LOOP",D(i).loop);toc(cell(v_transport(i),5,4));vedi("LOOP spento",!D(i).loop);
  zero();for(int m=0;m<4;m++){toc(cell(v_modes(i),4,m));snprintf(n,90,"modo pad %d %c",m,c);vedi(n,D(i).pad_mode==m);}
  for(int k=0;k<8;k++){SDL_Rect r=cell(v_pads(i,k/4),4,k%4);snprintf(n,90,"pad %d %c",k+1,c);
   zero();toc(r);vedi(n,D(i).hot[k]>=0);D(i).position=5;toc(r);vedi(n,D(i).playing&&D(i).position>5);
   zero();D(i).pad_mode=1;toc(r);vedi(n,audio_fx_active(&D(i),k));toc(r);vedi(n,!audio_fx_active(&D(i),k));
   zero();D(i).pad_mode=2;p=D(i).position;toc(r);vedi(n,D(i).position!=p);
   zero();D(i).pad_mode=3;toc(r);vedi(n,audio.sample[k].pcm!=NULL);audio.sample[k].playing=0;toc(r);vedi(n,audio.sample[k].playing);}
  zero();p=D(i).position;click_vita((i?640:14)+30,v_wave(i).y+5,0);vedi("onda del deck",D(i).position!=p);
  zero();p=D(i).position;click_vita(i?500:30,20,0);vedi("onda in alto",D(i).position!=p);
  zero();click_vita(v_pitch_x(i),v_pitch_y()+5,0);vedi("pitch",D(i).pitch>1.1f);toc(v_percent(i));vedi("pitch a zero",D(i).pitch==1);
  zero();click_vita(v_fader_x[i?4:0],V_EQ_Y+80,0);vedi("volume",D(i).volume<.2f);
  for(int k=0;k<3;k++){zero();active=i;click_vita(v_fader_x[k+1],V_EQ_Y+80,0);snprintf(n,90,"EQ %d %c",k,c);vedi(n,D(i).eq[k]<.2f);}
  zero();active=i;panel_mode=0;
  SDL_Rect b=v_center(140,43);toc(cell(v_live(0),3,1));vedi("LOOP",D(i).loop);double len=D(i).loop_end-D(i).loop_start;toc(cell(v_live(0),3,0));vedi("LOOP /2",fabs((D(i).loop_end-D(i).loop_start)*2-len)<1);toc(cell(v_live(0),3,2));toc(cell(v_live(0),3,2));vedi("LOOP x2",fabs((D(i).loop_end-D(i).loop_start)-len*2)<1);
  for(int k=0;k<9;k++)toc(cell(v_live(0),3,2));vedi("loop massimo 16",decks[i].loop_beats==16);for(int k=0;k<9;k++)toc(cell(v_live(0),3,0));vedi("loop minimo mezza",decks[i].loop_beats==.5f);
  zero();SDL_Rect q=cell(v_live(1),4,i*3);toc(q);vedi("BASSI",D(i).kill&&!D(1-i).kill);toc(q);vedi("BASSI ancora",!D(i).kill);
  zero();D(i).playing=1;toc(cell(v_live(1),4,1+i));vedi("ECHO",!D(i).playing&&D(i).echo_out>0);
  zero();q=cell(v_live(2),2,i);click_vita(q.x+6,q.y+9,0);vedi("filtro giu'",D(i).sweep<-.9f&&D(1-i).sweep==0);drag_control_vita(40+i,q.x+q.w-6,0);vedi("filtro su",D(i).sweep>.9f);drag_control_vita(40+i,q.x+q.w/2+3,0);vedi("filtro al centro",D(i).sweep==0);drag=-1;
  zero();panel_mode=3;toc(cell(v_center(186,43),2,i));vedi("KEY LOCK",D(i).keylock);
  zero();active=i;select_button(SDL_CONTROLLER_BUTTON_A);vedi("SELECT+croce",D(i).loop);select_button(SDL_CONTROLLER_BUTTON_X);vedi("SELECT+quadrato",D(i).kill);D(i).playing=1;select_button(SDL_CONTROLLER_BUTTON_Y);vedi("SELECT+triangolo",D(i).echo_out>0);
  for(int k=0;k<4;k++){zero();active=i;panel_mode=3;float o=D(i).track->bpm,g=D(i).track->beat;toc(cell(b,4,k));vedi("BPM/GRID",D(i).track->bpm!=o||D(i).track->beat!=g);}
  zero();active=i;panel_mode=1;click_vita(V_BAR_X+10,170,0);vedi("feedback",D(i).feedback<.1f);click_vita(V_BAR_X+140,195,0);vedi("tempo eco",D(i).delay_seconds>.7f);click_vita(V_BAR_X+10,215,0);vedi("filtro",D(i).filter<-.5f);
  panel_mode=2;click_vita(V_BAR_X+10,150,0);vedi("gain",D(i).gain<.3f);click_vita(V_BAR_X+10,180,0);vedi("wet",D(i).wet<.2f);}
 zero();panel_mode=2;click_vita(V_BAR_X+10,210,0);vedi("master",audio.master<.2f);
 panel_mode=4;click_vita(V_BAR_X+10,160,0);vedi("cuffia",audio.cue_volume<.2f);click_vita(V_BAR_X+100,200,0);vedi("mix cuffia",audio.cue_mix>.5f);drag=-1;
 zero();toc(cell(v_center(68,30),4,0));vedi("REC",recording.file!=NULL);toc(cell(v_center(68,30),4,0));vedi("REC ferma",recording.file==NULL);
 toc(cell(v_center(68,30),4,1));vedi("AUTO",automix);zero();
 for(int k=0;k<2;k++){toc(cell(v_center(68,30),4,2+k));vedi("CUE A/B cuffia",audio.split_cue&&audio.cue_deck==k);}
 for(int k=0;k<5;k++){toc(cell(v_center(102,30),5,k));vedi("schede",panel_mode==k);}
 zero();click_vita(V_CROSS_X1,V_CROSS_Y,0);vedi("crossfader",audio.cross>.95f);drag=-1;
 zero();toc(v_bottom(0));vedi("apri/chiudi pad",!expanded);expanded=1;toc(v_bottom(1));vedi("cambia deck",active==1);toc(v_bottom(2));vedi("scegli MP3",browsing);browsing=0;
 zero();float o=D(0).track->bpm;last_tap[0]=SDL_GetTicks()-600;toc(v_center(41,24));vedi("TAP",D(0).track->bpm!=o);
 /* il loop parte sempre sulla battuta, anche premendo in ritardo o in anticipo */
 for(int k=0;k<40;k++){zero();D(0).position=DJ_RATE*60+k*997;double da=D(0).position;loop_toggle();double beat=beat_frames(&D(0)),off=(D(0).loop_start-1000)/beat;off-=floor(off+.5);vedi("loop a tempo",fabs(off*beat)<1&&fabs(D(0).loop_start-da)<=beat/2+1);}
 zero();D(0).pad_mode=3;pad(0,1);vedi("campione cancellato",!audio.sample[0].pcm);pad(0,0);vedi("campione preso",audio.sample[0].pcm&&audio.sample[0].playing);pad(0,0);vedi("campione fermato",!audio.sample[0].playing);pad(0,0);vedi("campione riparte",audio.sample[0].playing);
 zero();pad(0,0);pad(0,1);vedi("cue cancellato",D(0).hot[0]<0);
 zero();loop_toggle();audio_scratch_begin(&D(0));audio_scratch_move(&D(0),1e6);audio_scratch_end(&D(0));vedi("lo scratch tiene il loop",D(0).loop&&D(0).position<D(0).loop_end);
 /* ---- la vista PC: mouse e tastiera ---- */
#define CLIC(r) do{SDL_Rect q_=(r);click(q_.x+q_.w/2,q_.y+q_.h/2,0);drag=-1;}while(0)
 handheld_preview=0;
 for(int i=0;i<2;i++){
  for(int k=0;k<4;k++){zero();CLIC(cell(pc_tabs(),4,k));vedi("PC scheda",panel_mode==k);}
  zero();active=i;panel_mode=0;CLIC(cell(pc_tool(0),3,1));vedi("PC LOOP",D(i).loop);double l=D(i).loop_end-D(i).loop_start;CLIC(cell(pc_tool(0),3,0));vedi("PC LOOP /2",fabs((D(i).loop_end-D(i).loop_start)*2-l)<1);CLIC(cell(pc_tool(0),3,2));vedi("PC LOOP x2",fabs(D(i).loop_end-D(i).loop_start-l)<1);
  zero();panel_mode=0;CLIC(cell(pc_tool(1),2,i));vedi("PC BASSI",D(i).kill&&!D(1-i).kill);
  zero();panel_mode=0;D(i).playing=1;CLIC(cell(pc_tool(2),2,i));vedi("PC ECHO",D(i).echo_out>0&&!D(i).playing);
  zero();panel_mode=0;SDL_Rect f=cell(pc_tool(3),2,i);click(f.x+5,f.y+8,0);vedi("PC filtro giu'",D(i).sweep<-.9f&&D(1-i).sweep==0);drag_control(40+i,f.x+f.w-5,f.y+8);vedi("PC filtro su",D(i).sweep>.9f);drag_control(40+i,f.x+f.w/2,f.y+8);vedi("PC filtro centro",D(i).sweep==0);drag=-1;
  for(int k=0;k<2;k++){zero();active=i;panel_mode=2;float bpm=D(i).track->bpm;double beat=D(i).track->beat;CLIC(cell(pc_tool(0),2,k));vedi("PC BPM",k?D(i).track->bpm>bpm:D(i).track->bpm<bpm);CLIC(cell(pc_tool(1),2,k));vedi("PC GRID",D(i).track->beat!=beat);}
  zero();panel_mode=2;CLIC(cell(pc_tool(2),2,i));vedi("PC KEY LOCK",D(i).keylock&&!D(1-i).keylock);
  for(int k=0;k<5;k++){zero();active=1-i;if(k==1||k==2)D(i).playing=k==1;double p0=D(i).position;CLIC(cell(pc_transport(i),5,k));vedi("PC trasporto",k==0?D(i).cue==p0:k==1?!D(i).playing:k==2?D(i).playing:k==3?active==i:D(i).loop);}
  for(int q=0;q<8;q++){zero();CLIC(cell(pc_pads(i,q/4),4,q%4));vedi("PC pad",D(i).hot[q]>=0);zero();CLIC(cell(pc_effects(i,q/4),4,q%4));vedi("PC effetto",audio_fx_active(&D(i),q)&&!audio_fx_active(&D(1-i),q));}
  for(int k=0;k<4;k++){zero();CLIC(cell(pc_modes(i),4,k));vedi("PC modo pad",D(i).pad_mode==k);}
  /* tastiera */
  zero();active=i;action(SDLK_o,0);vedi("tasto O",D(i).loop);l=D(i).loop_end-D(i).loop_start;action(SDLK_COMMA,0);vedi("tasto ,",D(i).loop_end-D(i).loop_start<l);action(SDLK_PERIOD,0);vedi("tasto .",fabs(D(i).loop_end-D(i).loop_start-l)<1);
  action(SDLK_k,0);vedi("tasto K",D(i).kill);action(SDLK_n,0);vedi("tasto N",D(i).keylock);D(i).playing=1;action(SDLK_e,0);vedi("tasto E",D(i).echo_out>0);panel_mode=0;action(SDLK_v,0);vedi("tasto V",panel_mode==3);action(SDLK_v,0);vedi("tasto V ancora",panel_mode==0);
 }
 zero();panel_mode=3;click(pc_tool(1).x+pc_tool(1).w-8,246,0);vedi("PC volume cuffia",audio.cue_volume>.85f);drag=-1;click(pc_tool(2).x+6,278,0);vedi("PC cue/master",audio.cue_mix<.15f);drag=-1;
 printf("controlli provati: %d, non funzionano: %d\n",fatti,male);return male!=0;}
