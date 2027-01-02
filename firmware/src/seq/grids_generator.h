/* Copyright 2011-2012 Emilie Gillet. Grids-derived; GPL-3.0-or-later. */
#ifndef X0X_GRIDS_GENERATOR_H
#define X0X_GRIDS_GENERATOR_H
#include <stdint.h>
#define GRIDS_STEPS 32u
#define GRIDS_CHANNELS 3u
typedef struct { uint8_t x,y,randomness,density[3]; uint32_t random_state; uint8_t step,perturbation[3]; } grids_generator_t;
void grids_generator_init(grids_generator_t*,uint32_t);
void grids_generator_set_position(grids_generator_t*,uint8_t,uint8_t);
void grids_generator_set_randomness(grids_generator_t*,uint8_t);
void grids_generator_set_density(grids_generator_t*,uint8_t,uint8_t);
void grids_generator_reset(grids_generator_t*);
uint8_t grids_generator_next(grids_generator_t*);
#endif
