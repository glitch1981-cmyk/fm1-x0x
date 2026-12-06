/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Juan Ignacio Antonucci (Juan Jiant)
 * CLAY timing and Euclidean primitives ported from JIANT DRONE CLAY.
 * Copyright and license notice retained; X0X adapter API.
 */
#include "clay_form.h"

static const uint8_t FVM_EU[16][2] = {
 {3,8},{5,8},{2,8},{3,16},{5,16},{7,16},{9,16},{4,16},
 {11,16},{5,12},{7,12},{4,12},{3,6},{2,6},{6,16},{13,16}
};
static const uint8_t CLAY_EUK[CLAY_FORM_EU_N][2] = {
 {0,0},{0,0},{1,1},{1,4},{2,4},{3,4},{1,8},{2,8},{3,8},{5,8},
 {7,8},{3,16},{5,16},{7,16},{9,16},{5,12},{7,12},{2,5},
 {3,5},{3,7},{4,7},{2,9},{4,9},{5,9},{4,11},{5,13}
};
typedef struct { uint8_t num, den, spb; } clay_res_t;
/* Resolution order and bar grid are JIANT's original CLAY_RES order. */
static const clay_res_t CLAY_RES[CLAY_FORM_RES_N] = {
 {64,1,64},{32,1,32},{16,1,16},{8,1,8},{4,1,4},{2,1,2},{1,1,1},
 {1,2,1},{1,4,1},{64,3,22},{32,3,11},{16,3,6},{8,3,3},{4,3,2},
 {48,1,48},{24,1,24},{12,1,12},{6,1,6},{3,1,3},
 {5,1,5},{10,1,10},{20,1,20},{7,1,7},{14,1,14},{28,1,28}
};
uint32_t clay_form_hash(uint32_t h)
{
 h *= 0x9E3779B1u;
 h ^= h >> 15;
 h *= 0x85EBCA77u;
 return h ^ (h >> 13);
}
static uint32_t fuse_euclid(uint32_t step, uint32_t seed)
{
 uint32_t h=clay_form_hash(seed*0x9E3779B1u+(step>>6)*0x85EBCA77u);
 uint32_t i,g[2];
 for(i=0;i<2u;i++){
  uint32_t e=(h>>(i*8u))&15u,k=FVM_EU[e][0],n=FVM_EU[e][1];
  uint32_t r=(h>>(16u+i*4u))&15u;
  g[i]=((step+r)*k)%n<k;
 }
 switch(h>>30){
 case 0:return g[0]|g[1];
 case 1:return (g[0]&g[1])|((step&15u)==0u);
 case 2:return g[0]^g[1];
 default:return (step>>4)&1u?g[1]:g[0];
 }
}
int clay_form_euclid(uint32_t euclid,uint32_t step,uint32_t seed,uint32_t lane)
{
 uint32_t k,n;
 euclid%=CLAY_FORM_EU_N;
 if(euclid==0u)return 0;
 if(euclid==1u)return (int)fuse_euclid(step,seed+lane*37u);
 k=CLAY_EUK[euclid][0]; n=CLAY_EUK[euclid][1];
 return (int)(((step%n)*k)%n<k);
}
uint32_t clay_form_step(uint32_t beat_q16,uint32_t resolution)
{
 const clay_res_t *q=&CLAY_RES[resolution%CLAY_FORM_RES_N];
 uint32_t bar=beat_q16>>18,pib=beat_q16&262143u;
 if(q->num<=q->den)
  return q->den==1u?bar:q->den==2u?bar>>1:bar>>2;
 return bar*q->spb+(q->den==1u?(pib*q->num)>>18:
        pib*q->num/((uint32_t)q->den<<18));
}

/* JIANT FORM's exact 55-entry internal shape order. */
static const char *const FORM_SHAPE[CLAY_FORM_SHAPE_N] = {
 "SINE","S&H","DRIFT","SPRING","STAIRS","BOUNCE","EXP UP","LOG DN","CHAOS","SWEEP","RND GATE","TRIPLET",
 "KICK","SNARE","HAT","OPEN HAT","CLAP","RIM","TOM","ZAP","BITHAT","NOISE DN","SWELL","CRASH",
 "RAMP UP","RAMP DN","TRI","GATE","ENV UP","ENV DN","RISER","STUTTER","STUT UP","DOWN","UP","REST",
 "ARP UP","ARP DN","ARP UPDN","ARP RND","CHORD m","CHORD M","SUS4","m7","CLUSTER","+OCT","+5TH","GLIDE DN",
 "FM x1/2","FM x1","FM x1.5","FM x2","FM x3","FM x5","FM x7"
};
const char *clay_form_shape_name(uint32_t shape)
{
    return FORM_SHAPE[shape % CLAY_FORM_SHAPE_N];
}
uint32_t clay_form_shape_from_ui(uint32_t ui_shape)
{
    ui_shape %= CLAY_FORM_SHAPE_N;
    return ui_shape < 12u ? ui_shape + 12u :
           ui_shape < 24u ? ui_shape - 12u : ui_shape;
}
