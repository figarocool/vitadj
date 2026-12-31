#ifndef VITADJ_DESKTOP_H
#define VITADJ_DESKTOP_H
#include <stddef.h>
int picker_open(char *error,size_t cap);
/* 0 pending, 1 selected, 2 cancelled, -1 error. */
int picker_poll(char *path,size_t cap);
void picker_close(void);
#endif
