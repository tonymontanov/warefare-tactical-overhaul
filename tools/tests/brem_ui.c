#include <stdio.h>
#include <string.h>
#include <assert.h>
#define readable(p,n) ((p)!=0)
#define wto_logf(...) ((void)0)
static int g_engine_ok, calls, checks, reject;
static unsigned char a[]={0xb8,36,0,0,0,0xc3}, b[]={0xb8,23,0,0,0,0xc3};
static void *va=a,*vb=b;
static int __attribute__((fastcall)) getid(void *c) { calls++; return *(int*)c; }
static void *game_addr(unsigned v){
 switch(v){
 case 0x10013B40:return getid;
 case 0x100EE478:return &va;
 case 0x100EE2E8:return &vb;
 case 0x1001C8A0:return a;
 case 0x1001C2D0:return b;
 default: assert(0);
 }
 return 0;
}
static int brem_fix_call(unsigned x,unsigned y,void *fn) {checks++; assert(x==0x100102D5 && y==0x10013B40);return !reject;}
#include "brem_ui.inc"
int main(void){
 int i;
 install_brem_ui();assert(checks==0);
 g_engine_ok=1; a[1]=0; install_brem_ui(); assert(checks==0);
 a[1]=36; vb=a; install_brem_ui(); assert(checks==0);
 vb=b; reject=1; install_brem_ui(); assert(checks==1);
 reject=0; install_brem_ui(); install_brem_ui(); assert(checks==2);
 for(i=0;i<38;i++) assert(brem_cursor_image(&i)==(i==36 ? 23 : i));
 i=36;assert(brem_cursor_image(&i)==23);
 i=0;assert(brem_cursor_image(&i)==0);assert(calls==40);
 puts("WTO BREM cursor OK");
 return 0;
}