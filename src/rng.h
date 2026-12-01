#ifndef SPACEINVADERS_RNG_H
#define SPACEINVADERS_RNG_H

#include <stdint.h>

/* A small deterministic random number generator (xorshift32), so a game
   seeded the same way plays out the same way, in tests and recordings. */
typedef struct {
  uint32_t state;
} Rng;

Rng rng_seed(uint32_t seed);

uint32_t rng_next(Rng *rng);

/* A whole number from 0 to n - 1. Returns 0 when n is 0 or less. */
int rng_int(Rng *rng, int n);

/* A number from 0 up to but not including 1. */
float rng_float(Rng *rng);

/* A number from lo up to but not including hi. */
float rng_range(Rng *rng, float lo, float hi);

#endif
