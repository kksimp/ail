#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
int main(int c,char**v){
 const char*m=v[1];const char*p=v[2];double t0=now();
 if(!strcmp(m,"read_bytes")){int fd=open(p,0);struct stat st;fstat(fd,&st);char*b=malloc(st.st_size);size_t n=0;while(n<st.st_size){ssize_t r=read(fd,b+n,st.st_size-n);if(r<=0)break;n+=r;}printf("%zu %.0f ms\n",n,(now()-t0)*1e3);}
 else if(!strcmp(m,"reader")){int fd=open(p,0);size_t ch=atol(v[3]);char*b=malloc(ch);size_t n=0;ssize_t r;while((r=read(fd,b,ch))>0)n+=r;printf("%zu %.0f ms\n",n,(now()-t0)*1e3);}
 else if(!strcmp(m,"write_bytes")){int fd=open(p,0);struct stat st;fstat(fd,&st);char*b=malloc(st.st_size);read(fd,b,st.st_size);close(fd);t0=now();int o=open(v[3],O_WRONLY|O_CREAT|O_TRUNC,0644);size_t n=0;while(n<st.st_size){ssize_t r=write(o,b+n,st.st_size-n);if(r<=0)break;n+=r;}close(o);printf("%zu %.0f ms\n",n,(now()-t0)*1e3);}
 else if(!strcmp(m,"copy")){size_t n=32<<20;char*a=malloc(n);memset(a,1,n);double t=now();char*b=malloc(n);memcpy(b,a,n);printf("copy %.1f ms %c\n",(now()-t)*1e3,b[n-1]+48);}
}
