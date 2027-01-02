/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <stdint.h>
#include "grids_generator.h"
int main(void){grids_generator_t a,b;uint8_t i;grids_generator_init(&a,1);grids_generator_init(&b,1);for(i=0;i<32;i++){uint8_t x=grids_generator_next(&a);assert(x==grids_generator_next(&b));assert(!(x&0xf8));}assert(a.step==0);grids_generator_set_density(&a,0,0);grids_generator_reset(&a);for(i=0;i<32;i++)assert(!(grids_generator_next(&a)&1));grids_generator_set_density(&a,0,255);grids_generator_set_position(&a,0,255);grids_generator_set_randomness(&a,255);grids_generator_reset(&a);for(i=0;i<64;i++)assert(!(grids_generator_next(&a)&0xf8));grids_generator_init(&b,2);assert(a.random_state!=b.random_state);return 0;}
