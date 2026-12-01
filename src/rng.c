#include "rng.h"

Rng rng_seed(uint32_t seed) {
  /* xorshift never leaves zero, so zero is swapped for a fixed seed. */
  return (Rng){seed != 0 ? seed : 0x9e3779b9u};
}

uint32_t rng_next(Rng *rng) {
  uint32_t x = rng->state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  rng->state = x;
  return x;
}

int rng_int(Rng *rng, int n) {
  if (n <= 0) {
    return 0;
  }
  return (int)(rng_next(rng) % (uint32_t)n);
}

float rng_float(Rng *rng) {
  /* The top 24 bits, which a float holds exactly. */
  return (float)(rng_next(rng) >> 8) / 16777216.0f;
}

float rng_range(Rng *rng, float lo, float hi) {
  return lo + (hi - lo) * rng_float(rng);
}
