#include "desktop.h"
#include "lang.h"
#include <stdio.h>
#include <string.h>
#if defined(__linux__) && !defined(__vita__) && !defined(__PSP__)
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
extern char **environ;
static pid_t child;
static int fd=-1,overflow;
static char result[4096];static size_t used;
int picker_open(char *error,size_t cap){
 if(child)return 1;
 int pipefd[2];if(pipe(pipefd)){snprintf(error,cap,"Impossibile aprire il selettore");return 0;}
 posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);
 posix_spawn_file_actions_adddup2(&actions,pipefd[1],STDOUT_FILENO);
 posix_spawn_file_actions_addclose(&actions,pipefd[0]);posix_spawn_file_actions_addclose(&actions,pipefd[1]);
 char title[120];snprintf(title,sizeof(title),"--title=%s",tr("Vita DJ - Carica un brano"));
 char *args[]={"zenity","--file-selection",title,"--file-filter=Audio | *.[mM][pP]3 *.[wW][aA][vV] *.[aA][iI][fF] *.[aA][iI][fF][fF] *.[fF][lL][aA][cC] *.[oO][gG][gG] *.[oO][gG][aA] *.[oO][pP][uU][sS]",NULL};
 int err=posix_spawnp(&child,"zenity",&actions,NULL,args,environ);posix_spawn_file_actions_destroy(&actions);close(pipefd[1]);
 if(err){close(pipefd[0]);child=0;snprintf(error,cap,"Installa zenity per la selezione file; puoi trascinare un brano");return 0;}
 fd=pipefd[0];fcntl(fd,F_SETFL,O_NONBLOCK);fcntl(fd,F_SETFD,FD_CLOEXEC);used=0;overflow=0;result[0]=0;return 1;
}
int picker_poll(char *path,size_t cap){
 if(!child)return 0;
 char block[512];ssize_t n;while((n=read(fd,block,sizeof(block)))>0){if(used+(size_t)n>=sizeof(result)){overflow=1;continue;}memcpy(result+used,block,(size_t)n);used+=(size_t)n;}
 int status;pid_t p=waitpid(child,&status,WNOHANG);if(!p)return 0;
 while((n=read(fd,block,sizeof(block)))>0){if(used+(size_t)n>=sizeof(result)){overflow=1;continue;}memcpy(result+used,block,(size_t)n);used+=(size_t)n;}
 close(fd);fd=-1;child=0;result[used]=0;
 if(overflow)return -1;
 if(p<0||!WIFEXITED(status))return -1;
 if(WEXITSTATUS(status)==1)return 2;
 if(WEXITSTATUS(status)!=0)return -1;
 if(used&&result[used-1]=='\n')result[--used]=0;
 if(!used)return 2;
 if(used>=cap)return -1;
 memcpy(path,result,used+1);return 1;
}
void picker_close(void){if(child){kill(child,SIGTERM);waitpid(child,NULL,0);child=0;}if(fd>=0){close(fd);fd=-1;}}
#else
int picker_open(char *error,size_t cap){snprintf(error,cap,"Selezione nativa disponibile su Linux; usa elenco interno");return 0;}
int picker_poll(char *path,size_t cap){(void)path;(void)cap;return 0;}
void picker_close(void){}
#endif
