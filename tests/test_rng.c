#include "rng.h"
#include "test.h"

static void test_same_seed_same_numbers(void) {
  Rng a = rng_seed(42);
  Rng b = rng_seed(42);
  for (int i = 0; i < 100; i++) {
    EXPECT_EQ(rng_next(&a), rng_next(&b));
  }
}

static void test_zero_seed_still_random(void) {
  Rng r = rng_seed(0);
  EXPECT(rng_next(&r) != 0);
}

static void test_ranges(void) {
  Rng r = rng_seed(7);
  for (int i = 0; i < 1000; i++) {
    int n = rng_int(&r, 5);
    float f = rng_float(&r);
    float g = rng_range(&r, -2.0f, 3.0f);
    EXPECT(n >= 0 && n < 5);
    EXPECT(f >= 0.0f && f < 1.0f);
    EXPECT(g >= -2.0f && g < 3.0f);
  }
  EXPECT_EQ(rng_int(&r, 0), 0);
}

int main(void) {
  RUN_TEST(test_same_seed_same_numbers);
  RUN_TEST(test_zero_seed_still_random);
  RUN_TEST(test_ranges);
  return TEST_REPORT();
}
