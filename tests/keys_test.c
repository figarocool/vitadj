/* PSP: niente touch. Ogni comando si deve raggiungere con le frecce e X deve fare quello che farebbe il dito. */
#define main vitadj_main
#include "../src/main.c"
#undef main
static int male,fatti;
static void vedi(const char*n,int ok){fatti++;if(!ok){male++;printf("NON VA: %s\n",n);}}
static Track *falso(int i){Track*t=calloc(1,sizeof*t);t->frames=DJ_RATE*200;t->pcm=calloc(t->frames*2,2);for(size_t k=0;k<t->frames*2;k++)t->pcm[k]=(int16_t)(9000*sin(k*.03));t->bpm=i?126:124;t->beat=1000;snprintf(t->path,1024,"/x%d.mp3",i);snprintf(t->name,256,"x%d.mp3",i);return t;}
static void zero(void){for(int i=0;i<2;i++){AudioDeck*d=&audio.deck[i];d->playing=d->loop=d->scratching=0;d->position=DJ_RATE*60;d->cue=0;for(int k=0;k<8;k++)d->hot[k]=-1;audio_fx_reset(d);d->fx_enabled=1;d->pad_mode=0;d->pitch=d->gain=d->volume=1;for(int k=0;k<3;k++)d->eq[k]=1;d->track->bpm=i?126:124;d->track->beat=1000;d->wet=.5f;d->sweep=0;d->kill=d->keylock=d->echo_out=0;}audio.cross=.5f;audio.master=.8f;audio.split_cue=0;automix_stop();help=config=browsing=0;panel_mode=0;expanded=1;active=0;decks[0].loop_beats=decks[1].loop_beats=0;drag=-1;snapshot();}
static void toc(SDL_Rect r){click_vita(r.x+r.w/2,r.y+r.h/2,0);drag=-1;snapshot();}
#define D(i) audio.deck[i]
#define UP SDL_CONTROLLER_BUTTON_DPAD_UP
#define DOWN SDL_CONTROLLER_BUTTON_DPAD_DOWN
#define LEFT SDL_CONTROLLER_BUTTON_DPAD_LEFT
#define RIGHT SDL_CONTROLLER_BUTTON_DPAD_RIGHT
static void tasto(int b,int giu){SDL_Event e;memset(&e,0,sizeof e);e.type=giu?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;e.cbutton.button=(Uint8)b;controller_event(&e);}
static void premi(int b){tasto(b,1);tasto(b,0);snapshot();}
static void tieni(int b,float sec){tasto(b,1);for(float t=0;t<sec;t+=1/60.f)controller_update(1/60.f);tasto(b,0);}
static void vai(SDL_Rect r){focus_x=r.x+r.w/2;focus_y=r.y+r.h/2;}
typedef struct {double v[40];} Stato;
static Stato stato(void){Stato s;memset(&s,0,sizeof s);int n=0;for(int i=0;i<2;i++){AudioDeck*d=&D(i);double a[]={d->playing,d->loop,d->position,d->cue,d->pitch,d->kill,d->echo_out>0,d->fx,d->keylock,d->pad_mode,d->loop_end-d->loop_start,d->track->beat,d->delay_on};for(size_t k=0;k<sizeof a/sizeof*a;k++)s.v[n++]=a[k];for(int k=0;k<2;k++)s.v[n++]=d->hot[k];}
 double g[]={panel_mode,active,expanded,browsing,automix,audio.split_cue,audio.cue_deck,recording.file!=NULL};for(size_t k=0;k<8;k++)s.v[n++]=g[k];return s;}
static void pronto(int scheda,int aperti){zero();keys_reset();select_held=0;browsing=help=config=0;active=0;panel_mode=scheda;expanded=aperti;D(0).playing=1;audio.split_cue=0;automix=0;if(recording.file)record_toggle();last_tap[0]=last_tap[1]=0;snapshot();}
int main(void){SDL_Init(SDL_INIT_AUDIO);if(!audio_init(&audio,NULL))return 1;SDL_PauseAudioDevice(audio.device,1);handheld_preview=2;for(int i=0;i<2;i++)audio_install(&audio,i,falso(i));
 static const int frecce[4]={UP,DOWN,LEFT,RIGHT};char n[120];int massimo=0;
 for(int aperti=0;aperti<2;aperti++)for(int scheda=0;scheda<5;scheda++){
  pronto(scheda,aperti);Spot s[80];int quanti=spots(s),passi[80],coda[80],testa=0,fine=0;for(int i=0;i<quanti;i++)passi[i]=-1;
#define QUALE(out) do{Spot f=focused();out=-1;for(int q=0;q<quanti;q++)if(!memcmp(&s[q],&f,sizeof f))out=q;}while(0)
  vai(cell(v_transport(0),5,2));int at;QUALE(at);passi[at]=0;coda[fine++]=at;
  while(testa<fine){int da=coda[testa++];for(int k=0;k<4;k++){vai(s[da].r);premi(frecce[k]);QUALE(at);if(at>=0&&passi[at]<0){passi[at]=passi[da]+1;coda[fine++]=at;}}}
  for(int i=0;i<quanti;i++){snprintf(n,sizeof n,"scheda %d pad %d: comando %d a %d,%d si raggiunge",scheda,aperti,i,s[i].r.x,s[i].r.y);vedi(n,passi[i]>=0);if(passi[i]>massimo)massimo=passi[i];}
  for(int i=0;i<quanti;i++){
   snprintf(n,sizeof n,"scheda %d pad %d: X sul comando %d a %d,%d",scheda,aperti,i,s[i].r.x,s[i].r.y);
   if(s[i].kind<0){pronto(scheda,aperti);toc(s[i].r);Stato dito=stato();pronto(scheda,aperti);vai(s[i].r);premi(SDL_CONTROLLER_BUTTON_A);Stato x=stato();vedi(n,!memcmp(&dito,&x,sizeof x));}
   else{pronto(scheda,aperti);active=s[i].kind==5||s[i].kind==3;for(int j=0;j<2;j++){D(j).feedback=.4f;D(j).delay_seconds=.5f;D(j).wet=.5f;}audio.cue_mix=audio.cue_volume=audio.master=.5f;vai(s[i].r);tasto(SDL_CONTROLLER_BUTTON_A,1);
    AudioDeck a=D(0),b=D(1);float c=audio.cross,m=audio.master,cv=audio.cue_volume,cm=audio.cue_mix;tieni(DOWN,.9f);
#define CAMBIA(x,y) ((x).pitch!=(y).pitch||(x).volume!=(y).volume||memcmp((x).eq,(y).eq,sizeof (x).eq)||(x).feedback!=(y).feedback||(x).delay_seconds!=(y).delay_seconds||(x).filter!=(y).filter||(x).gain!=(y).gain||(x).wet!=(y).wet||(x).sweep!=(y).sweep)
    vedi(n,CAMBIA(a,D(0))||CAMBIA(b,D(1))||c!=audio.cross||m!=audio.master||cv!=audio.cue_volume||cm!=audio.cue_mix);
    tasto(SDL_CONTROLLER_BUTTON_A,0);Spot f=focused();vedi("la selezione resta ferma mentre si muove un fader",!memcmp(&f,&s[i],sizeof f));
    audio.master=m;audio.cue_volume=cv;audio.cue_mix=cm;}
  }}
 /* scorciatoie */
 for(int i=0;i<2;i++){int dorso=i?SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:SDL_CONTROLLER_BUTTON_LEFTSHOULDER;pronto(0,0);active=1-i;premi(dorso);vedi("L/R scelgono il deck",active==i);
  pronto(0,0);active=i;tasto(SDL_CONTROLLER_BUTTON_LEFTSHOULDER,1);tieni(RIGHT,.8f);vedi("L+destra filtro",D(i).sweep>.2f&&D(1-i).sweep==0);tieni(LEFT,3);vedi("il filtro si ferma al centro",D(i).sweep==0);tieni(LEFT,.8f);vedi("poi riparte",D(i).sweep<-.2f);
  float p=D(i).pitch;tieni(UP,.8f);vedi("L+su pitch",D(i).pitch>p&&D(i).pitch<1.1f);tasto(SDL_CONTROLLER_BUTTON_LEFTSHOULDER,0);vedi("L usato con le frecce non cambia deck",active==i);
  pronto(0,0);active=i;tasto(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,1);tieni(DOWN,.8f);vedi("R+giu' volume",D(i).volume<.8f&&D(1-i).volume==1);audio.cross=.3f;tieni(RIGHT,3);vedi("il crossfader si ferma a meta'",audio.cross==.5f);tieni(RIGHT,3);vedi("crossfader fino in fondo",audio.cross==1);tasto(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,0);vedi("R usato con le frecce non cambia deck",active==i);
  pronto(0,0);active=i;D(i).playing=0;premi(SDL_CONTROLLER_BUTTON_START);vedi("START play",D(i).playing);premi(SDL_CONTROLLER_BUTTON_START);vedi("START pausa",!D(i).playing);
  premi(SDL_CONTROLLER_BUTTON_B);vedi("CERCHIO cue",D(i).cue>0);premi(SDL_CONTROLLER_BUTTON_X);vedi("QUADRATO sync",fabs(D(i).pitch-1)>.001);
  pronto(0,0);active=i;tasto(SDL_CONTROLLER_BUTTON_BACK,1);double at=D(i).position;premi(UP);vedi("SELECT+su salto",D(i).position!=at);premi(SDL_CONTROLLER_BUTTON_A);vedi("SELECT+X loop",D(i).loop);premi(SDL_CONTROLLER_BUTTON_X);vedi("SELECT+quadrato bassi",D(i).kill);premi(SDL_CONTROLLER_BUTTON_START);vedi("SELECT+START pad",expanded);
  premi(dorso);vedi("SELECT+L/R cuffia",audio.split_cue&&audio.cue_deck==i);D(i).playing=1;premi(SDL_CONTROLLER_BUTTON_Y);vedi("SELECT+triangolo eco",D(i).echo_out>0);tasto(SDL_CONTROLLER_BUTTON_BACK,0);vedi("SELECT usato non apre l'aiuto",!help);
  pronto(0,1);SDL_Rect q=cell(v_pads(i,0),4,0);vai(q);premi(SDL_CONTROLLER_BUTTON_A);vedi("X sul pad fissa il cue",D(i).hot[0]>=0);tasto(SDL_CONTROLLER_BUTTON_BACK,1);premi(SDL_CONTROLLER_BUTTON_A);tasto(SDL_CONTROLLER_BUTTON_BACK,0);vedi("SELECT+X lo cancella",D(i).hot[0]<0);}
 pronto(0,0);premi(SDL_CONTROLLER_BUTTON_BACK);vedi("SELECT apre l'aiuto",help);int fx=focus_x;premi(RIGHT);vedi("con l'aiuto aperto le frecce non spostano",focus_x==fx);premi(SDL_CONTROLLER_BUTTON_BACK);vedi("SELECT chiude l'aiuto",!help);
 premi(SDL_CONTROLLER_BUTTON_BACK);premi(SDL_CONTROLLER_BUTTON_Y);vedi("triangolo nell'aiuto apre About",help==2&&!browsing);premi(SDL_CONTROLLER_BUTTON_Y);vedi("triangolo torna ai comandi",help==1);toc(ABOUT_VITA);vedi("tocco: About",help==2);premi(SDL_CONTROLLER_BUTTON_B);vedi("cerchio chiude About",!help);
 pronto(0,0);premi(SDL_CONTROLLER_BUTTON_Y);vedi("TRIANGOLO apre i brani",browsing);browser_count=3;browser_selection=0;premi(DOWN);vedi("nell'elenco le frecce scorrono",browser_selection==1);
 pronto(0,0);vai(cell(v_transport(0),5,0));tieni(RIGHT,1.2f);Spot f=focused();vedi("tenendo la freccia la selezione corre",f.r.x>300);
 pronto(0,0);for(int i=0;i<2;i++){active=i;SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_CONTROLLERAXISMOTION;e.caxis.axis=SDL_CONTROLLER_AXIS_LEFTX;e.caxis.value=30000;controller_event(&e);vedi("la levetta prende il piatto del deck attivo",D(i).scratching&&!D(1-i).scratching);e.caxis.value=0;controller_event(&e);vedi("e lo lascia",!D(i).scratching);}
 /* elenco dei brani su cartelle vere */
 mkdir("brani",0777);mkdir("brani/a",0777);mkdir("brani/b",0777);for(int i=0;i<60;i++){snprintf(n,sizeof n,"brani/b/Brano %02d.mp3",i);FILE *f=fopen(n,"w");if(f)fclose(f);}
 pronto(0,0);browser_root=0;full_path("brani",browser_path,sizeof browser_path);browser_refresh();browsing=1;vedi("elenco cartelle",browser_count==3);
 premi(DOWN);premi(DOWN);premi(SDL_CONTROLLER_BUTTON_A);vedi("entra nella cartella",browser_count==61&&browser_selection==0);
 tieni(DOWN,2);vedi("freccia tenuta scorre",browser_selection>25&&browser_selection<45);int ferma=browser_selection;for(int k=0;k<60;k++)controller_update(1/60.f);vedi("lasciata si ferma",browser_selection==ferma);
 tieni(DOWN,4);vedi("si ferma in fondo",browser_selection==60);tieni(UP,6);vedi("e in cima",browser_selection==0);
 premi(SDL_CONTROLLER_BUTTON_B);vedi("uscendo resta sulla cartella",browser_count==3&&browser_selection==2);
 full_path("brani/b/Brano 07.mp3",browser_last[0],sizeof browser_last[0]);premi(SDL_CONTROLLER_BUTTON_A);browser_path_remember();browsing=0;premi(SDL_CONTROLLER_BUTTON_Y);vedi("riaprendo torna sull'ultimo brano",browsing&&browser_selection==8);
 /* la coda: si riempie, si sposta, si toglie, si svuota solo con conferma, e si ritrova riaccendendo */
#define NOME(i) (strrchr(tracks[i],'/')+1)
#define S SDL_CONTROLLER_BUTTON_START
#define QUA SDL_CONTROLLER_BUTTON_X
#define TRI SDL_CONTROLLER_BUTTON_Y
 remove(QUEUE_FILE);queue_load();vedi("coda vuota all'avvio",!track_count&&selection==-1);browser_selection=3;premi(QUA);vedi("quadrato aggiunge",track_count==1&&!strcmp(NOME(0),"Brano 02.mp3"));premi(QUA);vedi("non due volte",track_count==1);
 premi(S);vedi("START aggiunge la cartella",track_count==60&&!strcmp(NOME(1),"Brano 00.mp3"));premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);vedi("R salta una pagina",browser_selection==12);
 premi(TRI);vedi("triangolo apre la coda",queue_view&&browsing&&queue_sel==0);premi(DOWN);premi(DOWN);premi(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);vedi("L sposta su",queue_sel==1&&!strcmp(NOME(1),"Brano 01.mp3")&&!strcmp(NOME(2),"Brano 00.mp3"));
 premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);vedi("R sposta giu'",queue_sel==2&&!strcmp(NOME(2),"Brano 01.mp3"));premi(QUA);vedi("quadrato toglie",track_count==59&&!strcmp(NOME(2),"Brano 03.mp3"));
 selection=5;char dopo[1024];strcpy(dopo,tracks[6]);queue_sel=1;premi(QUA);vedi("togliendo sopra il prossimo non cambia",!strcmp(tracks[queue_next(NULL)],dopo));queue_sel=selection;premi(QUA);vedi("togliendo l'ultimo suonato il prossimo non cambia",!strcmp(tracks[queue_next(NULL)],dopo));
 selection=-1;vedi("il prossimo salta quello che suona",queue_next(tracks[0])==1);selection=track_count-1;vedi("in fondo ricomincia",queue_next(NULL)==0);
 queue_sel=track_count-1;premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);vedi("l'ultimo non scende",queue_sel==track_count-1);premi(QUA);vedi("tolto l'ultimo la selezione resta dentro",queue_sel==track_count-1);
 int quanti=track_count;queue_sel=0;premi(DOWN);premi(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);strcpy(dopo,tracks[0]);queue_save();track_count=0;queue_load();vedi("la coda si ritrova",track_count==quanti&&!strcmp(tracks[0],dopo));
 premi(S);vedi("START chiede conferma",track_count==quanti);premi(DOWN);premi(S);vedi("la conferma vale finche' non si fa altro",track_count==quanti);premi(S);vedi("START due volte svuota",track_count==0);premi(QUA);premi(SDL_CONTROLLER_BUTTON_A);premi(DOWN);vedi("coda vuota: i tasti non fanno danni",browsing&&queue_view&&!queue_sel);
 premi(SDL_CONTROLLER_BUTTON_B);vedi("cerchio torna ai brani",browsing&&!queue_view);
 {ListLayout l=list_layout();toc(l.top);vedi("tocco: coda",queue_view);toc(l.top);SDL_Rect q=cell(l.foot,4,2);toc(q);vedi("tocco: tutti in coda",track_count==60);toc(l.top);click_vita(300,l.y+l.h*4+5,0);vedi("tocco su una riga la sceglie",queue_sel==4&&browsing);toc(cell(l.foot,5,1));vedi("tocco: togli",track_count==59);click_vita(20,520,0);vedi("tocco fuori chiude",!browsing);}
 for(int i=0;i<300;i++){snprintf(n,sizeof n,"/finto/%d.mp3",i);queue_put(n);}vedi("coda piena a 256",track_count==MAX_TRACKS);queue_sel=0;queue_remove(0);vedi("si toglie anche da piena",track_count==MAX_TRACKS-1);
 track_count=0;selection=-1;queue_dirty=0;remove(QUEUE_FILE);
 /* taglio del suono durante lo scratch */
 for(int i=0;i<2;i++){pronto(0,0);active=i;D(0).playing=D(1).playing=0;D(i).playing=1;audio.cross=i;float suono[2048*2],forte=0,piano=0;double passo=D(i).pitch;
  SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_CONTROLLERAXISMOTION;e.caxis.axis=SDL_CONTROLLER_AXIS_LEFTX;e.caxis.value=30000;controller_event(&e);
  tasto(SDL_CONTROLLER_BUTTON_X,1);vedi("QUADRATO taglia il deck che scratcha",D(i).cut&&!D(1-i).cut);vedi("e non fa SYNC",D(i).pitch==passo);
  e.caxis.value=0;controller_event(&e);vedi("lasciata la levetta il taglio resta",D(i).cut&&!D(i).scratching);
  audio_render(&audio,suono,2048);audio_render(&audio,suono,2048);for(int k=0;k<4096;k++)piano=fmaxf(piano,fabsf(suono[k]));vedi("suono tagliato",piano<.001f);
  tasto(SDL_CONTROLLER_BUTTON_X,0);vedi("lasciato il quadrato si riapre",!D(i).cut);audio_render(&audio,suono,2048);audio_render(&audio,suono,2048);for(int k=0;k<4096;k++)forte=fmaxf(forte,fabsf(suono[k]));vedi("il suono torna",forte>.05f);
  premi(SDL_CONTROLLER_BUTTON_X);vedi("fuori dallo scratch resta SYNC",!D(i).cut&&D(i).pitch!=passo);}
 printf("tasti PSP provati: %d, non funzionano: %d, mosse al massimo per un comando: %d\n",fatti,male,massimo);return male!=0;}
