/* Le sei lingue: frasi complete, segni % uguali, lettere presenti nel carattere, guide dentro il riquadro, scelta e salvataggio. */
#define main vitadj_main
#include "../src/main.c"
#undef main
static int male,fatti;
static void vedi(const char *cosa,const char *frase,int ok){fatti++;if(!ok){male++;printf("NON VA: %s: %s\n",cosa,frase);}}
static void segni(const char *s,char *out){for(;*s;s++)if(*s=='%'){do *out++=*s++;while(*s&&!isalpha((unsigned char)*s)&&*s!='%');*out++=*s;}*out=0;}
static int largo(TTF_Font *f,const char *s){int w=0;TTF_SizeUTF8(f,s,&w,NULL);return w;}
static Uint32 lettera(const unsigned char **p){const unsigned char *s=*p;Uint32 c=*s++;int n=c>=0xe0?2:c>=0xc0?1:0;if(n)c&=n==2?15:31;while(n--)c=c<<6|(*s++&63);*p=s;return c;}
static void sistema(const char *lang,int attesa){setenv("LANG",lang,1);setenv("LC_ALL",lang,1);unsetenv("LANGUAGE");lang_set(-1);vedi("lingua del sistema",lang,lang_now()==attesa);}
int main(int argc,char **argv){
 (void)argc;if(SDL_Init(0)||TTF_Init())return 1;TTF_Font *pc=TTF_OpenFont(argv[1],13),*vita=TTF_OpenFont(argv[1],16),*psp=TTF_OpenFont(argv[1],9);if(!pc||!vita||!psp)return 1;
 for(size_t r=0;r<lang_rows();r++)for(int l=0;l<LANGS;l++){const char *s=lang_row(r,l),*it=lang_row(r,0);vedi("manca la traduzione",it,s&&*s);if(!s)continue;
  char a[64],b[64];segni(it,a);segni(s,b);/* "1%." e' testo da mostrare, non un segno da riempire */ vedi("segni % diversi",s,strstr(it,"1%.")||!strcmp(a,b));
  for(const unsigned char *p=(const unsigned char*)s;*p;)vedi("lettera assente nel carattere",s,TTF_GlyphIsProvided32(pc,lettera(&p)));
  lang_set(l);vedi("traduzione",s,!strcmp(tr(it),s));vedi("tradotta due volte cambia",s,!strcmp(tr(tr(it)),s));}
 for(int l=0;l<LANGS;l++){lang_set(l);
  for(size_t k=0;k<sizeof pc_help/sizeof*pc_help;k++)vedi("guida PC troppo larga",tr(pc_help[k]),largo(pc,tr(pc_help[k]))<=795);
  /* sulle console una riga lunga si stringe: fino al 15% si legge ancora bene */
  for(size_t k=0;k<sizeof vita_help/sizeof*vita_help;k++)vedi("guida Vita troppo larga",tr(vita_help[k]),largo(vita,tr(vita_help[k]))<=770*1.15);
  for(size_t k=0;k<sizeof psp_help/sizeof*psp_help;k++)vedi("guida PSP troppo larga",tr(psp_help[k]),largo(psp,tr(psp_help[k]))*2<=770*1.15);
  static const char *basso[]={"CROCE play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","L deck A   R deck B   START apre i pad   SELECT aiuto   SELECT + tasto: altri comandi"},*bpsp[]={"START play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","FRECCE scegli   X premi   L+frecce filtro/pitch   R+frecce cross/volume   SELECT aiuto"};
  for(int k=0;k<2;k++){vedi("riga Vita in basso",tr(basso[k]),largo(vita,tr(basso[k]))<=936);vedi("riga PSP in basso",tr(bpsp[k]),largo(psp,tr(bpsp[k]))*2<=942);}
  /* simboli dei tasti nel carattere, e comandi dell'elenco che si leggono senza stringersi troppo */
  static const Uint32 simboli[]={0x2715,0x25a1,0x25b3,0x25cb,0x25b6};for(int k=0;k<5;k++)vedi("simbolo","tasti",TTF_GlyphIsProvided32(pc,simboli[k]));
  static const char *piede[]={"IN CODA","TUTTI","INDIETRO","CARICA","TOGLI","SU","GIU'","SVUOTA"},*con[]={"\u25a1","START","\u25cb","\u2715","\u25a1","L","R","START"};
  for(int k=0;k<8;k++){char r[90];snprintf(r,sizeof r,"%s  %s",con[k],tr(piede[k]));int posto=(k<3?187:149)-6;vedi("comando Vita stretto",r,largo(vita,r)<=posto*1.2);vedi("comando PSP stretto",r,largo(psp,r)*2<=posto*1.2);}}
 sistema("it_IT.UTF-8",LANG_IT);sistema("en_US.UTF-8",LANG_EN);sistema("es_MX.UTF-8",LANG_ES);sistema("fr_CA.UTF-8",LANG_FR);sistema("de_AT.UTF-8",LANG_DE);sistema("pt_BR.UTF-8",LANG_PT);sistema("ja_JP.UTF-8",LANG_EN);sistema("C",LANG_EN);
 /* scelta a mano, salvata e riletta; dopo l'ultima si torna all'automatica */
 setenv("LANG","de_DE.UTF-8",1);setenv("LC_ALL","de_DE.UTF-8",1);remove(LANGUAGE_FILE);language_load();vedi("senza file","automatica",lang_choice()==-1&&lang_now()==LANG_DE);
 handheld_preview=1;help=1;
 for(int l=0;l<LANGS;l++){action(SDLK_RIGHT,0);vedi("freccia destra",lang_code(l),lang_now()==l&&help);lang_set(-1);language_load();vedi("riletta dal file",lang_code(l),lang_choice()==l);}
 action(SDLK_RIGHT,0);vedi("torna automatica","auto",lang_choice()==-1);action(SDLK_LEFT,0);vedi("freccia sinistra","pt",lang_choice()==LANG_PT);
 click_vita(700,70,0);vedi("tocco sulla lingua","auto",lang_choice()==-1&&help);click_vita(300,300,0);vedi("tocco altrove chiude","guida",!help);
 handheld_preview=0;config=1;click(500,490,0);vedi("PC: pulsante lingua","it",lang_choice()==LANG_IT&&config);
 printf("lingue, controlli provati: %d, non funzionano: %d\n",fatti,male);return male!=0;}
