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


/* ---- Original JIANT DRONE CLAY gesture composer, adapted to X0X's fixed-point DSP API.
 * The five shape families and their 55 algorithms retain JIANT's internal ordering.
 * Sequencer events and voice/DEST routing remain in the X0X adapter (clay.c). */
#include "fastmath.h"

enum { FPG_TAB, FPG_HIT, FPG_GES, FPG_NOTE, FPG_FM };
enum { S_SINE=0, S_KICK=12, S_RAMPUP=24, S_ENVUP=28, S_ENVDN=29, S_REST=35 };

typedef struct { uint8_t num, den; } clay_form_rate_t;
static const clay_form_rate_t CLAY_GESTURE_RATE[CLAY_FORM_RES_N] = {
    {64,1},{32,1},{16,1},{8,1},{4,1},{2,1},{1,1},{1,2},{1,4},
    {64,3},{32,3},{16,3},{8,3},{4,3},{48,1},{24,1},{12,1},{6,1},{3,1},
    {5,1},{10,1},{20,1},{7,1},{14,1},{28,1}
};

static int32_t form_fexp(uint32_t x)
{
    if (x >= 15u * 256u) return 0;
    uint32_t u = x & 255u;
    int32_t m = 32768 - (int32_t)((u * (21512u - ((u * 5128u) >> 8))) >> 8);
    m >>= x >> 8;
    return m > 32767 ? 32767 : m;
}
static uint32_t form_isqrt(uint32_t x)
{
    uint32_t r = 0, bit = 1u << 30;
    while (bit > x) bit >>= 2;
    while (bit) {
        if (x >= r + bit) { x -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}
static int32_t form_sine(uint32_t phase)
{
    return (int32_t)(fm_sin_turns((float)phase * (1.0f / 4294967296.0f)) * 32767.0f);
}
static int form_oneshot(uint32_t sh)
{
    return sh / 12u == FPG_HIT || sh == S_ENVDN || sh == 3u || sh == 5u;
}

/* JIANT's 12 TABLES and 12 GESTURE curves. tau is in each modulator's RATE steps, Q8. */
static int32_t form_shape(uint32_t sh, uint32_t tau, uint32_t seed)
{
    uint32_t g = sh % 12u;
    if (sh / 12u == FPG_GES) switch (g) {
    case 0: return (int32_t)((tau & 1023u) << 5);
    case 1: return 32767 - (int32_t)((tau & 1023u) << 5);
    case 2: { int32_t x = (int32_t)((tau & 1023u) << 6); return x < 32768 ? x : 65535 - x; }
    case 3: return (tau & 511u) < 256u ? 32767 : 0;
    case 4: return tau >= 1024u ? 32767 : (int32_t)(tau << 5);
    case 5: return form_fexp((tau * 332u) >> 8);
    case 6: { int32_t r = tau >= 4096u ? 32767 : (int32_t)(tau << 3); return r * r >> 15; }
    case 7: return (tau & 127u) < 64u ? 32767 : 0;
    case 8: { uint32_t q = (tau * tau) >> 13; int32_t a = 9830 + (int32_t)(tau << 4); return (q & 127u) < 64u ? (a > 32767 ? 32767 : a) : 0; }
    case 9: return -32767;
    default: return 32767;
    }
    switch (g) {
    case 0: return form_sine(tau << 22);
    case 1: return (int32_t)(clay_form_hash(seed + (tau >> 8)) & 65535u) - 32768;
    case 2: {
        uint32_t i = tau >> 10, f = tau & 1023u;
        int32_t a = (int32_t)(clay_form_hash(seed + i) & 65535u) - 32768;
        int32_t b = (int32_t)(clay_form_hash(seed + i + 1u) & 65535u) - 32768;
        return a + (b - a) * (int32_t)f / 1024;
    }
    case 3: return form_fexp((tau * 185u) >> 8) * form_sine(tau * (3u << 22) + 0x40000000u) >> 15;
    case 4: return (int32_t)((tau >> 10) & 3u) * 10922;
    case 5: { int32_t s = form_sine((tau * tau) << 9); return (s < 0 ? -s : s) * form_fexp((tau * 92u) >> 8) >> 15; }
    case 6: { int32_t r = tau >= 2340u ? 32767 : (int32_t)(tau * 14u); return (r * r >> 15) * r >> 15; }
    case 7: { uint32_t s = tau >= 3276u ? 32767u : tau * 10u; return 32767 - (int32_t)form_isqrt(s << 15); }
    case 8: return (int32_t)(clay_form_hash(seed * 7u + (tau >> 7)) & 32767u);
    case 9: return (int32_t)((tau & 16383u) << 1);
    case 10: return (clay_form_hash(seed + (tau >> 7)) & 3u) ? 0 : 32767;
    default: return ((tau * 3u) & 1023u) < 512u ? 32767 : 0;
    }
}
static int32_t form_henv(uint32_t g, uint32_t tau)
{
    switch (g) {
    case 0: case 3: return form_fexp((tau * 591u) >> 8);
    case 1: { int32_t a = tau >= 7u ? 32767 : (int32_t)(tau * 5120u); return form_fexp((tau * 1477u) >> 8) * a >> 15; }
    case 2: { int32_t a = tau >= 5u ? 32767 : (int32_t)(tau * 7680u); return form_fexp((tau * 5170u) >> 8) * a >> 15; }
    case 4: return tau < 77u ? ((((tau * 10u) >> 8) & 1u) ? 6554 : 32767) : form_fexp(((tau - 77u) * 1108u) >> 8);
    case 5: return form_fexp((tau * 4800u) >> 8);
    case 6: case 7: return form_fexp((tau * 923u) >> 8);
    case 8: return form_fexp((tau * 2954u) >> 8);
    case 9: return form_fexp((tau * 258u) >> 8);
    case 10: { int32_t r = tau >= 2048u ? 32767 : (int32_t)(tau << 4); return r * r >> 15; }
    default: return form_fexp((tau * 166u) >> 8);
    }
}
typedef struct { uint8_t p0, p1; uint16_t pr; uint8_t nz; int8_t cut; } clay_hit_profile_t;
static const clay_hit_profile_t CLAY_HIT_PROFILE[12] = {
    {55,31,3324,0,-20},{55,50,5170,14,40},{100,100,0,24,60},{100,100,0,24,60},
    {76,76,0,18,40},{79,76,4800,0,30},{50,43,1847,0,0},{96,36,1477,0,30},
    {108,108,0,30,60},{84,84,0,30,30},{84,84,0,30,30},{103,103,0,24,60}
};
static const int8_t FORM_ARP[3][6] = {{0,3,7,12,0,0},{12,7,3,0,0,0},{0,3,7,12,7,3}};
static const int8_t FORM_CH[5][4] = {{0,3,7,0},{0,4,7,0},{0,5,7,0},{0,3,7,10},{0,1,2,3}};

void clay_gesture_reset(clay_gesture_state_t *s)
{
    if (s) {
        uint32_t i;
        for (i=0;i<CLAY_FORM_GESTURES;i++) s->gesture[i].active=0;
        for (i=0;i<4u;i++) s->modulation[i]=0;
        s->hit_trigger=0;
        s->clock_q18=0;
    }
}
void clay_gesture_spawn(clay_gesture_state_t *s, uint32_t sh, uint32_t mod,
                        uint32_t velocity, uint32_t decay, uint32_t key)
{
    uint32_t i, b = 0;
    clay_gesture_t *g;
    if (!s) return;
    for (i=0;i<CLAY_FORM_GESTURES;i++) {
        if (!s->gesture[i].active) { b=i; break; }
        if (s->gesture[i].start_clock_q18 < s->gesture[b].start_clock_q18) b=i;
    }
    g=&s->gesture[b]; g->shape=(uint8_t)(sh%CLAY_FORM_SHAPE_N); g->mod=(uint8_t)(mod&3u);
    g->velocity=(uint8_t)(velocity>127u?127u:velocity); g->key=(uint8_t)(key>255u?255u:key);
    g->length=(uint16_t)(64u+(decay>127u?127u:decay)*32u);
    g->active=1; g->start_clock_q18=s->clock_q18;
    if (g->shape/12u==CLAY_FORM_HIT) s->hit_trigger=1;
}

static void clay_gesture_eval(clay_gesture_state_t *s, const uint8_t amount[4],
                              const uint8_t decay[4], const uint8_t rate[4],
                              clay_gesture_out_t *o)
{
    uint32_t i; int32_t M[4]={0,0,0,0};
    o->semitones=o->note_energy=o->hit_pitch_q4=o->hit_amount=o->hit_gain=o->hit_noise=o->hit_cutoff=0;
    o->hit_trigger=s->hit_trigger;
    s->hit_trigger=0;
    for(i=0;i<CLAY_FORM_GESTURES;i++) {
        clay_gesture_t *g=&s->gesture[i]; uint32_t m,sh,pg,k,d16,tau,ri; int32_t amt,dec,e,gn;
        if(!g->active) continue;
        m=g->mod&3u; sh=g->shape; pg=sh/12u; k=sh%12u;
        d16=(s->clock_q18-g->start_clock_q18)>>2;
        amt=amount[m]; dec=decay[m]; ri=rate[m]; if(ri>=CLAY_FORM_RES_N)ri=CLAY_FORM_RES_N-1u;
        tau=(uint32_t)(((uint64_t)d16*CLAY_GESTURE_RATE[ri].num)/(1024u*CLAY_GESTURE_RATE[ri].den));
        gn=amt*g->velocity*2;
        if(pg==FPG_HIT) {
            uint32_t th=d16>>6; int32_t A; const clay_hit_profile_t *h;
            if(th>=8192u){g->active=0;continue;}
            th=th*(384u-2u*(uint32_t)dec)>>8;
            if(th>=2048u){g->active=0;continue;}
            h=&CLAY_HIT_PROFILE[k]; A=form_henv(k,th)*gn>>15;
            o->hit_gain+=A; o->hit_noise+=(int32_t)h->nz*A; o->hit_cutoff+=(int32_t)h->cut*A;
            if(A>o->hit_amount){o->hit_amount=A;o->hit_pitch_q4=(int32_t)h->p1*16+
                (((int32_t)h->p0-(int32_t)h->p1)*16*(h->pr?form_fexp((th*h->pr)>>8):32767)>>15);}
            M[m]+=A; continue;
        }
        if(form_oneshot(sh)){if(tau>=2048u){g->active=0;continue;}e=32767;}
        else { e=form_fexp((tau*369u)/(g->length|1u)); if(e<200){g->active=0;continue;} }
        {
            int32_t a=e*gn>>15;
            if(pg==FPG_NOTE) {
                int32_t sem;
                if(k<3u) sem=FORM_ARP[k][(tau>>8)%(k==2u?6u:4u)];
                else if(k==3u){static const int8_t R[7]={0,3,5,7,10,12,15};sem=R[clay_form_hash(g->start_clock_q18+(tau>>8))%7u];}
                else if(k<9u){const int8_t *ch=FORM_CH[k-4u];sem=ch[(tau>>6)%(k==7u||k==8u?4u:3u)];}
                else if(k==9u)sem=12; else if(k==10u)sem=7; else sem=-(int32_t)(tau>=512u?12:tau*12u/512u);
                o->semitones+=sem*4096*a>>15; o->note_energy+=a; M[m]+=sem*a/12; continue;
            }
            if(pg==FPG_FM) {
                static const uint8_t R2[7]={1,2,3,4,6,10,14};
                int32_t v=form_sine(tau*(uint32_t)R2[k%7u]<<23);
                M[m]+=v*a>>15; continue;
            }
            if(sh==S_REST){M[m]-=a;continue;}
            { int32_t v=form_shape(sh,tau,g->start_clock_q18); M[m]+=v*a>>15; }
        }
    }
    for(i=0;i<4u;i++){s->modulation[i]=(int16_t)((M[i]>>8)>1024?1024:(M[i]>>8)<-1024?-1024:(M[i]>>8));o->modulation[i]=s->modulation[i];}
}
void clay_gesture_advance(clay_gesture_state_t *s, uint32_t delta_q16,
                          const uint8_t amount[4], const uint8_t decay[4],
                          const uint8_t rate[4], clay_gesture_out_t *out)
{
    if(!s||!amount||!decay||!rate||!out)return;
    s->clock_q18 += delta_q16 << 2;
    clay_gesture_eval(s,amount,decay,rate,out);
}
