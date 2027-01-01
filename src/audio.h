#ifndef VITADJ_AUDIO_H
#define VITADJ_AUDIO_H
#include <SDL.h>
#include <stdint.h>
#define DJ_RATE 44100
#define DJ_WAVE 512
#define DJ_PADS 8
/* Quanto si puo' aspettare la scheda senza perdere registrazione: 12 secondi, sulla PSP uno e mezzo. */
#ifdef __PSP__
#define DJ_RECORD_RING 65536
#else
#define DJ_RECORD_RING 524288
#endif
#define DJ_FX_DRIVE 1
#define DJ_FX_CRUSH 2
#define DJ_FX_TREMOLO 4
#define DJ_FX_FLANGER 8
#define DJ_FX_REVERB 16
/* PCM is immutable after decoding. All live controls are protected by the SDL audio lock. */
#ifdef __PSP__
/* Riserva di musica sulla PSP: sei secondi per deck, di cui due e mezzo gia' suonati. */
#define DJ_STREAM_FRAMES (DJ_RATE*6)
#define DJ_STREAM_BEHIND (DJ_RATE*5/2)
typedef struct {int16_t *pcm;size_t frames;float wave[DJ_WAVE];float bpm,beat;char path[1024],name[256];unsigned char *cover;size_t cover_size;SDL_mutex *stream_mutex;SDL_Thread *stream_thread;SDL_atomic_t stream_stop;int16_t *stream_pcm;long long stream_start,stream_end,stream_request;} Track;
#else
/* mono: i brani troppo lunghi per la memoria stanno su un canale solo. */
typedef struct {int16_t *pcm;int mono;size_t frames;float wave[DJ_WAVE];float bpm,beat;char path[1024],name[256];unsigned char *cover;size_t cover_size;} Track;
#endif
typedef struct {
 Track *track;double position,cue,hot[DJ_PADS],loop_start,loop_end;int playing,loop,pad_mode,fx,scratching,fx_enabled;
 float pitch,gain,volume,eq[3],wet,filter,peak,low[2],high[2],filter_state[2];
 float feedback,delay_seconds,fx_phase;double scratch_target,scratch_speed;
 float delay[DJ_RATE*2];size_t delay_at;int delay_on;
 /* Filtro del DJ: a sinistra toglie gli alti, a destra i bassi, al centro non tocca niente. */
 float sweep,sweep_now,sweep_state[2][2];
 int kill;float kill_now,kill_state[2][4];int cut;float cut_now;/* taglio del suono durante lo scratch */
 /* Uscita con eco: quanti campioni di coda restano da suonare. */
 int echo_out,echo_length;size_t echo_tap;
 /* Tonalita' bloccata: si suonano pezzetti a velocita' naturale, incollati dove le onde combaciano. */
 int keylock;long long grain,grain_old;int grain_left,grain_fade;
} AudioDeck;
typedef struct {int16_t *pcm;size_t frames;double position;int playing;} Sampler;
typedef struct {
 SDL_AudioDeviceID device;AudioDeck deck[2];Sampler sample[DJ_PADS];float cross,master,peak,cue_volume,cue_mix,limit;int split_cue,cue_deck;
 int recording;unsigned long long record_total,record_lost;int16_t record[DJ_RECORD_RING*2];size_t record_read,record_write;
} Audio;
Track *track_decode(const char *path,char *error,size_t cap);
Track *track_decode_progress(const char *path,char *error,size_t cap,SDL_atomic_t *progress);
/* Dal volume nel tempo (100 valori al secondo) ricava BPM e prima battuta. Ritorna 0 se non c'e' un ritmo chiaro. */
int audio_beatgrid(float *env,size_t count,float *bpm,float *beat);
void track_free(Track *track);
int audio_init(Audio *a,const char *device);
void audio_close(Audio *a);
void audio_lock(Audio *a);
void audio_unlock(Audio *a);
Track *audio_install(Audio *a,int deck,Track *track);
void audio_render(Audio *a,float *out,size_t frames);
int audio_sampler_capture(Audio *a,int pad,int deck,char *error,size_t cap);
void audio_seek(AudioDeck *d,double frame);
void audio_scratch_begin(AudioDeck *d);
void audio_scratch_move(AudioDeck *d,double frames);
void audio_scratch_end(AudioDeck *d);
void audio_fx_toggle(AudioDeck *d,int effect);
int audio_fx_active(const AudioDeck *d,int effect);
void audio_fx_reset(AudioDeck *d);
/* Ferma il brano lasciando una coda di eco lunga otto battute al massimo. */
void audio_echo_out(AudioDeck *d);
/* 1 se dal nome il file sembra un brano che sappiamo leggere. */
int audio_supported(const char *name);
#endif
