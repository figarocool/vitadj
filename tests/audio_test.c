#include "audio.h"
#include "record.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static float energy(float *v,size_t frames){double sum=0;for(size_t i=0;i<frames*2;i++)sum+=v[i]*v[i];return (float)(sum/(frames*2));}
static float channel_energy(float *v,size_t frames,int channel){double sum=0;for(size_t i=0;i<frames;i++)sum+=v[i*2+channel]*v[i*2+channel];return (float)(sum/frames);}
int main(int argc,char **argv){
 assert(argc==5);assert(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_TIMER)==0);Audio *a=calloc(1,sizeof(*a));assert(a&&audio_init(a,NULL));SDL_PauseAudioDevice(a->device,1);
 char error[256];SDL_atomic_t decode_progress;SDL_AtomicSet(&decode_progress,0);Track *first=track_decode_progress(argv[1],error,sizeof(error),&decode_progress);assert(first&&SDL_AtomicGet(&decode_progress)==100);assert(first->frames>DJ_RATE*7&&first->frames<DJ_RATE*9);assert(first->bpm>115&&first->bpm<125);
 Track *mono=track_decode(argv[2],error,sizeof(error));assert(mono&&mono->frames>DJ_RATE);for(size_t i=0;i<mono->frames;i++)assert(mono->pcm[2*i]==mono->pcm[2*i+1]);
 assert(!track_decode(argv[3],error,sizeof(error)));assert(error[0]);
 Track *art=track_decode(argv[4],error,sizeof(error));assert(art&&art->cover_size>4&&art->cover[0]==0xff&&art->cover[1]==0xd8);track_free(art);
 track_free(audio_install(a,0,first));track_free(audio_install(a,1,mono));float out[4096*2];
 a->deck[0].playing=a->deck[1].playing=1;a->cross=0;a->split_cue=1;a->cue_deck=1;a->cue_mix=0;audio_render(a,out,4096);assert(channel_energy(out,4096,0)>1e-5f&&channel_energy(out,4096,1)>1e-5f);assert(fabsf(channel_energy(out,4096,0)-channel_energy(out,4096,1))>1e-8f);a->cue_mix=1;audio_seek(&a->deck[0],0);audio_seek(&a->deck[1],0);audio_render(a,out,4096);assert(fabsf(channel_energy(out,4096,1)/channel_energy(out,4096,0)-a->cue_volume*a->cue_volume)<.03f);a->split_cue=0;a->cue_mix=0;a->deck[1].playing=0;audio_seek(&a->deck[0],0);
 a->deck[0].playing=1;a->cross=0;audio_render(a,out,4096);assert(energy(out,4096)>1e-5);assert(a->deck[0].position==4096);
 a->deck[0].playing=0;audio_render(a,out,4096);assert(energy(out,4096)==0);
 a->deck[0].playing=1;a->cross=1;audio_seek(&a->deck[0],0);audio_render(a,out,4096);assert(energy(out,4096)<1e-12);
 a->cross=0;a->deck[0].pitch=1.2f;audio_seek(&a->deck[0],0);audio_render(a,out,4096);assert(fabs(a->deck[0].position-4096*1.2)<.01);
 AudioDeck *d=&a->deck[0];d->pitch=1;d->loop=1;d->loop_start=1000;d->loop_end=2000;audio_seek(d,1998);audio_render(a,out,4096);assert(d->position>=1000&&d->position<=2000);
 d->loop=0;audio_seek(d,0);d->eq[0]=d->eq[1]=d->eq[2]=0;audio_render(a,out,4096);assert(energy(out,4096)==0);d->eq[0]=d->eq[1]=d->eq[2]=1;
 // Every FX must process both channels independently, and bypass / WET=0 must restore dry audio.
 float baseline[8192],effect[8192];
 for(int channel=0;channel<2;channel++){
  AudioDeck *fxdeck=&a->deck[channel];a->cross=(float)channel;a->deck[1-channel].playing=0;fxdeck->playing=1;fxdeck->pitch=1;fxdeck->loop=0;
  for(int e=0;e<8;e++){
   audio_fx_reset(fxdeck);audio_seek(fxdeck,0);audio_render(a,baseline,4096);
   audio_seek(fxdeck,0);fxdeck->wet=1;fxdeck->fx_phase=0;audio_fx_toggle(fxdeck,e);audio_render(a,effect,4096);
   double delta=0;for(int k=0;k<8192;k++){assert(isfinite(effect[k])&&fabs(effect[k])<=1);delta+=fabs(effect[k]-baseline[k]);}assert(delta>.01);
   audio_seek(fxdeck,0);fxdeck->wet=0;audio_render(a,effect,4096);for(int k=0;k<8192;k++)assert(fabs(effect[k]-baseline[k])<1e-6);
   audio_seek(fxdeck,0);fxdeck->wet=1;fxdeck->fx_enabled=0;audio_render(a,effect,4096);for(int k=0;k<8192;k++)assert(fabs(effect[k]-baseline[k])<1e-6);fxdeck->fx_enabled=1;
  }
  audio_fx_reset(fxdeck);
  // Combine all effects, including feedback, for a sustained bounded output.
  for(int e=0;e<8;e++)audio_fx_toggle(fxdeck,e);
  fxdeck->feedback=.8f;audio_seek(fxdeck,0);
  for(int block=0;block<16;block++){audio_render(a,effect,4096);for(int k=0;k<8192;k++)assert(isfinite(effect[k])&&fabs(effect[k])<=1);}
  audio_fx_reset(fxdeck);fxdeck->wet=.5f;fxdeck->feedback=.35f;
 }
 a->cross=0;a->deck[0].playing=1;a->deck[1].playing=1;audio_seek(&a->deck[0],0);audio_seek(&a->deck[1],0);audio_render(a,baseline,4096);
 for(int e=0;e<8;e++)audio_fx_toggle(&a->deck[1],e);
 audio_seek(&a->deck[0],0);audio_seek(&a->deck[1],0);audio_render(a,effect,4096);for(int k=0;k<8192;k++)assert(fabs(effect[k]-baseline[k])<1e-6);audio_fx_reset(&a->deck[1]);a->deck[1].playing=0;
 // Reverse/forward scratch must move the audible playhead, holding the record mutes it.
 d->playing=0;audio_seek(d,DJ_RATE);audio_scratch_begin(d);audio_scratch_move(d,-4096);audio_render(a,out,4096);assert(d->position<DJ_RATE-4000&&energy(out,4096)>1e-10);audio_scratch_move(d,8192);audio_render(a,out,4096);assert(d->position>DJ_RATE+4000);audio_render(a,out,4096);assert(energy(out,4096)<1e-12);audio_scratch_end(d);assert(!d->playing);audio_render(a,out,4096);assert(energy(out,4096)==0);
 d->playing=1;audio_seek(d,DJ_RATE);audio_scratch_begin(d);audio_scratch_move(d,-5000);audio_render(a,out,4096);audio_scratch_end(d);double resumed=d->position;audio_render(a,out,4096);assert(d->playing&&d->position>resumed);
 audio_seek(d,0);assert(audio_sampler_capture(a,0,0,error,sizeof(error)));track_free(audio_install(a,0,NULL));audio_render(a,out,4096);assert(energy(out,4096)>1e-5);a->sample[0].playing=0;
 a->deck[1].playing=1;a->cross=1;a->master=8;audio_render(a,out,4096);for(int i=0;i<8192;i++)assert(isfinite(out[i])&&fabs(out[i])<=1);
 a->master=.8f;Recording r={0};assert(recording_start(&r,a,error,sizeof(error)));audio_render(a,out,4096);assert(recording_stop(&r,a));FILE *file=fopen(r.path,"rb");assert(file);fseek(file,0,SEEK_END);assert(r.mp3?ftell(file)>1500:ftell(file)==44+4096*4);fclose(file);unlink(r.path);unlink(r.list);
 audio_seek(&a->deck[1],a->deck[1].track->frames-2);audio_render(a,out,4096);assert(!a->deck[1].playing);
 audio_close(a);free(a);SDL_Quit();puts("Audio tests passed: MP3/stereo/mono, BPM, pause, crossfader, pitch, seek, loop, EQ, sampler ownership, limiter, WAV, EOF, 8 FX A/B, bypass/wet, combined FX, scratch/reverse/hold/release");return 0;
}
