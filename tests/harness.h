#include "../src/engine.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char*KN[]={"A","B","C","D","E","F","MTH","PRG","CST","VAR","UP","NXT","QUOTE","STO","EVAL","LEFT","DOWN","RIGHT","SIN","COS","TAN","SQRT","POW","INV","ENTER","NEG","EEX","DEL","BS","ALPHA","7","8","9","DIV","SHL","4","5","6","MUL","SHR","1","2","3","MINUS","ON","0",".","SPC","PLUS"};
static int kid(const char*s){for(int i=0;i<49;i++)if(!strcmp(s,KN[i]))return i;fprintf(stderr,"key? %s\n",s);exit(2);}
static void show(void){uint8_t p[131*64];bool on=eng_lcd(p);printf("on=%d ann=%02x depth=%d idle=%d ill=%ld\n",on,eng_annunciators(),eng_depth(),eng_idle(),illegal_count);if(!on)return;
 for(int y=0;y<64;y+=2){for(int x=0;x<131;x++){int a=p[y*131+x],b=p[(y+1)*131+x];fputs(a?b?"█":"▀":b?"▄":" ",stdout);}puts("");}}
static int settle(int max){int t=0,q=0;while(t<max){eng_run(82,4);t+=82;if(eng_idle()){if(++q>12)break;}else q=0;}return t;}
static void load(const char*f){static uint8_t b[1<<20];FILE*fp=fopen(f,"rb");if(!fp){perror(f);exit(2);}size_t n=fread(b,1,sizeof b,fp);fclose(fp);char e[200];if(!eng_load_rom(b,n,e,200)){puts(e);exit(1);}}
static void keys(const char*s){char b[4000];strcpy(b,s);for(char*t=strtok(b," ");t;t=strtok(0," ")){eng_queue_tap(kid(t));}settle(8192*60);}
static int shotn;static void shot(const char*nm){uint8_t p[131*64];bool on=eng_lcd(p);char f[99];sprintf(f,"/tmp/shots/%02d_%s.pgm",shotn++,nm);FILE*o=fopen(f,"wb");fprintf(o,"P5\n131 64\n255\n");for(int i=0;i<131*64;i++)fputc(on&&p[i]?20:200,o);fclose(o);}
