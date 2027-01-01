/* Un controller finto manda gli stessi eventi di uno vero: collegamento, tasti, grilletti, levette, distacco. */
#define main vitadj_main
#include "../src/main.c"
#undef main
#include <assert.h>
static SDL_Joystick *stick;
static void giro(float dt){SDL_Event e;while(SDL_PollEvent(&e))controller_event(&e);controller_update(dt);}
static void tasto(int b,int giu){SDL_JoystickSetVirtualButton(stick,b,(Uint8)giu);giro(0);}
static void premi(int b){tasto(b,1);tasto(b,0);}
static void grilletto(int destro,float quanto){SDL_JoystickSetVirtualAxis(stick,destro?SDL_CONTROLLER_AXIS_TRIGGERRIGHT:SDL_CONTROLLER_AXIS_TRIGGERLEFT,(Sint16)(-32768+quanto*65535));giro(0);}
static int vicino(float a,float b){return fabsf(a-b)<.03f;}
#define D(i) audio.deck[i]
int main(void){
 SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
 assert(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_GAMECONTROLLER)&&audio_init(&audio,NULL));SDL_PauseAudioDevice(audio.device,1);handheld_preview=1;
 for(int i=0;i<2;i++){Track *t=calloc(1,sizeof(*t));t->frames=DJ_RATE*120;t->pcm=calloc(t->frames*2,2);t->bpm=120;snprintf(t->path,sizeof(t->path),"/x%d.mp3",i);audio_install(&audio,i,t);D(i).position=DJ_RATE*30;}
 giro(0);int prima=controller!=NULL;if(prima){SDL_GameControllerClose(controller);controller=NULL;}
 int id=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);assert(id>=0);stick=SDL_JoystickOpen(id);assert(stick);
 grilletto(0,0);grilletto(1,0);assert(controller);/* collegato a programma aperto */
 if(SDL_GameControllerGetJoystick(controller)!=stick){SDL_GameControllerClose(controller);controller=SDL_GameControllerOpen(id);}
 snapshot();premi(SDL_CONTROLLER_BUTTON_A);assert(D(0).playing);premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);assert(active==1);premi(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);assert(active==0);
 /* filtro: graduale, torna dov'era, resta sul deck da cui e' partito */
 grilletto(0,.53f);assert(vicino(D(0).sweep,-.5f)&&D(1).sweep==0);grilletto(0,1);assert(vicino(D(0).sweep,-1));grilletto(0,0);assert(D(0).sweep==0);
 D(0).sweep=.3f;grilletto(1,.53f);assert(vicino(D(0).sweep,.8f));premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);assert(active==0);active=1;grilletto(1,1);assert(vicino(D(0).sweep,1)&&D(1).sweep==0);grilletto(1,0);assert(vicino(D(0).sweep,.3f));active=0;D(0).sweep=0;
 /* un tocco leggerissimo non conta */
 grilletto(0,.04f);assert(D(0).sweep==0);grilletto(0,0);
 /* crossfader con SHARE: il filtro non si muove, neanche lasciando SHARE per primo, e l'aiuto non si apre */
 audio.cross=.5f;tasto(SDL_CONTROLLER_BUTTON_BACK,1);grilletto(1,1);for(int i=0;i<30;i++)giro(1/60.f);assert(audio.cross>.99f);grilletto(1,0);grilletto(0,1);for(int i=0;i<15;i++)giro(1/60.f);assert(vicino(audio.cross,.5f));
 tasto(SDL_CONTROLLER_BUTTON_BACK,0);assert(!help);float fermo=audio.cross;grilletto(0,.9f);giro(1);assert(audio.cross==fermo&&D(0).sweep==0);grilletto(0,0);grilletto(0,1);assert(vicino(D(0).sweep,-1));grilletto(0,0);
 /* SHARE premuto mentre il filtro e' aperto: il filtro si richiude */
 grilletto(1,1);tasto(SDL_CONTROLLER_BUTTON_BACK,1);grilletto(1,.9f);assert(D(0).sweep==0);grilletto(1,0);tasto(SDL_CONTROLLER_BUTTON_BACK,0);help=0;
 /* anteprima in cuffia */
 tasto(SDL_CONTROLLER_BUTTON_BACK,1);premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);assert(audio.split_cue&&audio.cue_deck==1&&active==0);premi(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);assert(!audio.split_cue);tasto(SDL_CONTROLLER_BUTTON_BACK,0);assert(!help);
 premi(SDL_CONTROLLER_BUTTON_BACK);assert(help);premi(SDL_CONTROLLER_BUTTON_BACK);assert(!help);
 /* scollegato con tutto premuto: non resta niente di incantato */
 SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_LEFTX,30000);giro(0);assert(D(0).scratching);grilletto(1,1);assert(D(0).sweep>.9f);tasto(SDL_CONTROLLER_BUTTON_BACK,1);
 SDL_JoystickDetachVirtual(id);giro(0);assert(!controller&&!D(0).scratching&&D(0).sweep==0&&!select_held&&!trigger_cross);
 puts("Controller tests passed: hotplug, buttons, analog filter, crossfader, headphone cue, unplug");return 0;
}
