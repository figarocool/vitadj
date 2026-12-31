#include "desktop.h"
#include <stdio.h>
#include <unistd.h>
int main(void){char error[512],path[4096];if(!picker_open(error,sizeof(error))){fprintf(stderr,"%s\n",error);return 1;}for(int i=0;i<500;i++){int state=picker_poll(path,sizeof(path));if(state){picker_close();if(state==1){puts(path);return 0;}return state==2?2:3;}usleep(10000);}picker_close();return 4;}
