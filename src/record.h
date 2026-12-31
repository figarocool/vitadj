#ifndef VITADJ_RECORD_H
#define VITADJ_RECORD_H
#include "audio.h"
#include <stdio.h>
typedef struct {FILE *file;uint32_t bytes;char path[256];int failed;} Recording;
int recording_start(Recording *r,Audio *a,char *error,size_t cap);
int recording_flush(Recording *r,Audio *a);
int recording_stop(Recording *r,Audio *a);
#endif
