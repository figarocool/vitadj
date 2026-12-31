#include "audio.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#undef main

int main(int argc,char **argv){
 assert(argc==2);assert(SDL_Init(SDL_INIT_AUDIO|SDL_INIT_TIMER)==0);
 Audio *a=calloc(1,sizeof(*a));assert(a&&audio_init(a,NULL));SDL_PauseAudioDevice(a->device,1);
 char error[256]={0};Track *t=track_decode(argv[1],error,sizeof(error));if(!t)fprintf(stderr,"%s\n",error);
 assert(t&&t->frames>DJ_RATE*2&&t->pcm==NULL);track_free(audio_install(a,0,t));assert(a->deck[0].track);
 a->deck[0].playing=1;a->cross=0;
 float out[2048*2];int ready=0;
 for(int wait=0;wait<300&&!ready;wait++){Track *stream=a->deck[0].track;SDL_LockMutex(stream->stream_mutex);ready=stream->stream_end>=2048;SDL_UnlockMutex(stream->stream_mutex);if(!ready)SDL_Delay(10);}
 assert(ready);audio_render(a,out,2048);double energy=0;for(size_t i=0;i<2048*2;i++)energy+=out[i]*out[i];assert(energy>1e-4);
 audio_seek(&a->deck[0],DJ_RATE*5);audio_render(a,out,1);ready=0;for(int wait=0;wait<300&&!ready;wait++){Track *stream=a->deck[0].track;SDL_LockMutex(stream->stream_mutex);ready=stream->stream_start>=DJ_RATE*5&&stream->stream_end>stream->stream_start;SDL_UnlockMutex(stream->stream_mutex);if(!ready)SDL_Delay(10);}assert(ready);audio_render(a,out,2048);energy=0;for(size_t i=0;i<2048*2;i++)energy+=out[i]*out[i];assert(energy>1e-4);
 audio_close(a);free(a);SDL_Quit();puts("PSP stream test passed: bounded PCM cache and decoded playback");return 0;
}
