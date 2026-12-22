#include "harness.h"
/* H: convert utf8 tokens */
static int conv(const char*s,uint8_t*o){static const struct{const char*u;uint8_t c;}T[]={{"→",0x8d},{"«",0xab},{"»",0xbb},{"√",0x83},{"∫",0x84},{"Σ",0x85},{"π",0x87},{"∂",0x88},{"≤",0x89},{"≥",0x8a},{"≠",0x8b},{"∠",0x80},{"÷",0xf7},{"×",0xd7},{"°",0xb0},{"µ",0xb5},{"²",0xb2},{"↓",0x8f},{"↑",0x90},{"Δ",0x91}};int n=0;while(*s){int h=0;for(unsigned i=0;i<sizeof T/sizeof*T;i++){int l=strlen(T[i].u);if(!strncmp(s,T[i].u,l)){o[n++]=T[i].c;s+=l;h=1;break;}}if(!h)o[n++]=*s++;}return n;}
static int fails,total;static char last[8000];
static void run(const char*cmd,int secs){uint8_t b[8000];int n=conv(cmd,b);if(!eng_push_string(b,n)){puts("push failed");;show();exit(1);}eng_queue_tap(0);settle(8192*secs);}
static void T(const char*cmd,const char*exp){char c[8000];sprintf(c,"CLEAR IFERR %s THEN ERRM END →STR",cmd);run(c,600);int n=eng_level_text(1,last,8000);if(n<0)strcpy(last,"<none>");uint8_t e[8000];int en=conv(exp,e);total++;if(n!=en||memcmp(last,e,en)){fails++;printf("FAIL %-46s got [%s] want [%s]\n",cmd,last,exp);if(n<0)show();}else printf("ok   %-46s %s\n",cmd,exp);}
int main(int argc,char**argv){if(argc<2){puts("usage: functions path/to/gxrom-r");return 2;}load(argv[1]);eng_run(8192*4,1);keys("F");
 /* bootstrap: "{ STR→ } MENU" STR→ */
 uint8_t b[100];int n=conv("{ STR→ } MENU",b);printf("push %d\n",eng_push_string(b,n));keys("ALPHA ALPHA SIN COS RIGHT SHR 0 ENTER");show();
#include "cases.inc"
 printf("%d/%d passed, illegal=%ld\n",total-fails,total,illegal_count);return fails;}
