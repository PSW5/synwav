/* cc -I<fm1-base folder with fastmath.h> tests/sound_levels.c -lm: every sound by itself: peak, loudness, centre of its spectrum */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define SX_TEST
#include "fastmath.h"
#include "../surge.c"
#include "../matter.c"
#include "../blow.c"
static float L[44100*8],R[44100*8]; static int N;
static void go(float s){ int n=(int)(s*SR/BLK); while(n--){ bs_run(L+N,R+N); N+=BLK; } }
static void zero(int sp){ N=0; bs_init(); for(int k=0;k<4;k++)bs_f[0].body[k]=bs_f[1].body[k]=50; bs_f[0].sp=bs_f[1].sp=(uint8_t)sp; bs_f[0].on=1; bs_f[1].on=0; bs_f[0].x=.5f; bs_fight=1; for(int k=0;k<4;k++)bs_fall[k].id=0; go(.3f); N=0; }
static void stat(const char*n){ if(getenv("RAW")){ char p[400]; sprintf(p,"%s/%s.raw",getenv("RAW"),n); FILE*f=fopen(p,"wb"); for(int i=0;i<N;i++){float q[2]={L[i],R[i]};fwrite(q,4,2,f);} fclose(f);}  double e=0,pk=0,c=0,ce=0; int bad=0; for(int i=1;i<N;i++){ double v=fmax(fabs(L[i]),fabs(R[i])); if(!(v<1.01))bad++; if(v>pk)pk=v; e+=L[i]*L[i]+R[i]*R[i]; double d=L[i]-L[i-1]; c+=d*d; ce+=L[i]*L[i]; }
 printf("%-20s peak %5.1f dB  rms %5.1f dB  centre %5.0f Hz bad %d\n",n,20*log10(pk+1e-9),10*log10(e/2/N+1e-12),sqrt(c/(ce+1e-12))*44100/6.2832,bad); }
int main(void){ static const char*SN[]={"stone","deep","shell","steel","rain"}; char b[64];
 for(int sp=0;sp<4;sp++){ zero(sp); go(1); sprintf(b,"%s idle",SN[sp]); stat(b);
  zero(sp); bs_put3(0,SE_RISE,0,0,13,128); for(int i=0;i<40;i++){bs_f[0].chg=(uint8_t)(i*6);go(.02f);} sprintf(b,"%s shot up",SN[sp]); stat(b);
  for(int k=2;k<27;k+=11){ zero(sp); bs_put3(0,SE_BURST,(uint32_t)k*4/27,200,(uint32_t)k,128); go(1); sprintf(b,"%s burst key %d",SN[sp],k); stat(b);} 
  zero(sp); bs_put3(0,SE_LOST,0,255,0,40); go(1); sprintf(b,"%s lost",SN[sp]); stat(b);
  static const int EV[]={SE_GROW,SE_THROW,SE_SHOW,SE_TAP,SE_OUT,SE_JOIN}; static const char*EN[]={"grow","throw","show","tap","out","join"};
  for(int k=0;k<6;k++){ zero(sp); bs_put3(0,(uint32_t)EV[k],0,220,0,128); go(k<2||k==3?1:3); sprintf(b,"%s %s",SN[sp],EN[k]); stat(b);} }
 for(int h=0;h<5;h++) for(int c=1;c<7;c+=4){ zero(0); bs_put3(0,SE_KILL,(uint32_t)h,90+18*c,(uint32_t)c,128); go(1); sprintf(b,"kill %s chain %d",SN[h],c); stat(b);} 
 for(int h=0;h<5;h+=2){ zero(0); for(int i=0;i<100;i++){ bs_fall[0].x=.3f; bs_fall[0].y=i*.01f; bs_fall[0].sp=(uint8_t)h; bs_fall[0].id=1; go(.03f);} sprintf(b,"falling %s",SN[h]); stat(b);} 
 return 0; }
