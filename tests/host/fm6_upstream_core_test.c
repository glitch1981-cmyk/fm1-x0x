/* SPDX-License-Identifier: Apache-2.0
 * Copyright 2012 Google Inc.
 * Copyright 2016-2025 Pascal Gauthier.
 * Reference kernel follows hugelton/Felucca fm6_core.c at
 * f5b8b5d84fa322ec662f8918d78701a7366345d9.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "fm6_tables.h"
#include "fm6_pitch.h"
#include "fm6_span.h"

#define N 32u
#define THRESH 1120
static const uint8_t alg_ref[32][6] = {
 {0xc1,0x11,0x11,0x14,0x01,0x14},{0x01,0x11,0x11,0x14,0xc1,0x14},
 {0xc1,0x11,0x14,0x01,0x11,0x14},{0xc1,0x11,0x94,0x01,0x11,0x14},
 {0xc1,0x14,0x01,0x14,0x01,0x14},{0xc1,0x94,0x01,0x14,0x01,0x14},
 {0xc1,0x11,0x05,0x14,0x01,0x14},{0x01,0x11,0xc5,0x14,0x01,0x14},
 {0x01,0x11,0x05,0x14,0xc1,0x14},{0x01,0x05,0x14,0xc1,0x11,0x14},
 {0xc1,0x05,0x14,0x01,0x11,0x14},{0x01,0x05,0x05,0x14,0xc1,0x14},
 {0xc1,0x05,0x05,0x14,0x01,0x14},{0xc1,0x05,0x11,0x14,0x01,0x14},
 {0x01,0x05,0x11,0x14,0xc1,0x14},{0xc1,0x11,0x02,0x25,0x05,0x14},
 {0x01,0x11,0x02,0x25,0xc5,0x14},{0x01,0x11,0x11,0xc5,0x05,0x14},
 {0xc1,0x14,0x14,0x01,0x11,0x14},{0x01,0x05,0x14,0xc1,0x14,0x14},
 {0x01,0x14,0x14,0xc1,0x14,0x14},{0xc1,0x14,0x14,0x14,0x01,0x14},
 {0xc1,0x14,0x14,0x01,0x14,0x04},{0xc1,0x14,0x14,0x14,0x04,0x04},
 {0xc1,0x14,0x14,0x04,0x04,0x04},{0xc1,0x05,0x14,0x01,0x14,0x04},
 {0x01,0x05,0x14,0xc1,0x14,0x04},{0x04,0xc1,0x11,0x14,0x01,0x14},
 {0xc1,0x14,0x01,0x14,0x04,0x04},{0x04,0xc1,0x11,0x14,0x04,0x04},
 {0xc1,0x14,0x04,0x04,0x04,0x04},{0xc4,0x04,0x04,0x04,0x04,0x04}
};
typedef struct { int32_t level_in,gain_out,freq,phase; } ref_op_t;
static void op_run(int32_t *out,const int32_t *in,int32_t ph,int32_t fr,
                   int32_t g1,int32_t g2,int add)
{
 int32_t dg=(g2-g1+16)>>5,g=g1; uint32_t i;
 for(i=0;i<N;i++){
  uint32_t p=(uint32_t)ph+(in?(uint32_t)in[i]:0u);
  const int16_t *s=&SINE[(p>>14)&1023u];
  int32_t y; g+=dg;
  y=(int32_t)(((int64_t)(s[0]+(((s[1]-s[0])*(int32_t)(p&0x3fffu))>>14))*g)>>15);
  out[i]=add?out[i]+y:y; ph=(int32_t)((uint32_t)ph+(uint32_t)fr);
 }
}
static void op_fb(int32_t *out,int32_t ph,int32_t fr,int32_t g1,int32_t g2,
                  int32_t fb[2],int32_t shift,int add)
{
 int32_t dg=(g2-g1+16)>>5,g=g1,y0=fb[0],y=fb[1]; uint32_t i;
 for(i=0;i<N;i++){
  int32_t sfb=(y0+y)>>(shift+1); uint32_t p; const int16_t *s;
  g+=dg; y0=y; p=(uint32_t)ph+(uint32_t)sfb; s=&SINE[(p>>14)&1023u];
  y=(int32_t)(((int64_t)(s[0]+(((s[1]-s[0])*(int32_t)(p&0x3fffu))>>14))*g)>>15);
  out[i]=add?out[i]+y:y; ph=(int32_t)((uint32_t)ph+(uint32_t)fr);
 }
 fb[0]=y0; fb[1]=y;
}
/* Independent full-block implementation of Felucca fm6_core_render(). */
static void reference(int32_t *out,ref_op_t op[6],uint32_t a,int32_t fb[2],int32_t sh)
{
 int32_t bus[2][N]; uint8_t has[3]={0,0,0}; uint32_t k;
 for(k=0;k<6;k++){
  uint32_t f=alg_ref[a&31u][k],ib=(f>>4)&3u,ob=f&3u;
  int add=(f&4u)!=0; int32_t *dst=ob?bus[ob-1u]:out;
  int32_t g1=op[k].gain_out,g2=fm6_exp2(op[k].level_in-(14<<24),FM6_EXP2);
  op[k].gain_out=g2;
  if(g1>=THRESH||g2>=THRESH){
   if(!has[ob]) add=0;
   if(!ib||!has[ib]){
    if((f&0xc0u)==0xc0u&&sh<16) op_fb(dst,op[k].phase,op[k].freq,g1,g2,fb,sh,add);
    else op_run(dst,0,op[k].phase,op[k].freq,g1,g2,add);
   }else op_run(dst,bus[ib-1u],op[k].phase,op[k].freq,g1,g2,add);
   has[ob]=1;
  }else if(!add) has[ob]=0;
  op[k].phase=(int32_t)((uint32_t)op[k].phase+((uint32_t)op[k].freq<<5));
 }
}
static uint32_t state=0x6d2b79f5u;
static uint32_t rnd(void){state^=state<<13;state^=state>>17;state^=state<<5;return state;}
static void check_case(uint32_t a,int segmented)
{
 ref_op_t r[6]; fm6_span_operator_t x[6]; int32_t fr[2],fx[2],yr[N]={0},yx[N]={0};
 static const uint8_t chunks[]={1,7,3,5,16,2,9};
 uint32_t k,off=0,ci=0; int32_t sh=(int32_t)(rnd()%9u);
 for(k=0;k<6;k++){
  r[k].level_in=(int32_t)((13u+rnd()%5u)<<24)+(int32_t)(rnd()&0xffffffu);
  r[k].gain_out=(int32_t)(rnd()%30000u); r[k].freq=(int32_t)(rnd()&0xffffffu); r[k].phase=(int32_t)rnd();
  x[k].phase=r[k].phase;x[k].freq=r[k].freq;x[k].gain_start=r[k].gain_out;
  x[k].gain_target=fm6_exp2(r[k].level_in-(14<<24),FM6_EXP2);
 }
 fr[0]=fx[0]=(int32_t)rnd();fr[1]=fx[1]=(int32_t)rnd();
 reference(yr,r,a,fr,sh);
 if(!segmented) (void)fm6_span_core_run(yx,x,a,fx,sh,0,N,SINE);
 else while(off<N){uint32_t n=chunks[ci++%(sizeof(chunks)/sizeof(chunks[0]))];if(n>N-off)n=N-off;
  (void)fm6_span_core_run(yx+off,x,a,fx,sh,off,n,SINE);off+=n;}
 for(k=0;k<N;k++) assert(yr[k]==yx[k]);
 assert(fr[0]==fx[0]&&fr[1]==fx[1]);
 for(k=0;k<6;k++){
  assert(r[k].phase==(int32_t)((uint32_t)x[k].phase+((uint32_t)x[k].freq<<5)));
  assert(r[k].gain_out==x[k].gain_target);
 }
}
int main(void){
 uint32_t a,t;for(a=0;a<32;a++)for(t=0;t<128;t++){check_case(a,0);check_case(a,1);}
 puts("FM6 core: exact sample and state match to pinned Felucca kernel, all 32 algorithms, full and segmented blocks: ok");
 return 0;
}
