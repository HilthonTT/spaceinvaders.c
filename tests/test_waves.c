#include "test.h"
#include "waves.h"

#include <string.h>

static void test_layouts_are_well_formed(void) {
  EXPECT(waves_layout_count() > 0);
  for (int l = 0; l < waves_layout_count(); l++) {
    int aliens = 0;
    for (int r = 0; r < FORMATION_ROWS; r++) {
      const char *row = waves_layout_row(l, r);
      EXPECT(row != NULL);
      EXPECT_EQ(strlen(row), (size_t)FORMATION_COLUMNS);
      for (int c = 0; c < FORMATION_COLUMNS; c++) {
        EXPECT(strchr("ABC.", row[c]) != NULL);
        aliens += row[c] != '.' ? 1 : 0;
      }
    }
    EXPECT(aliens >= 20);
  }
  EXPECT(waves_layout_row(-1, 0) == NULL);
  EXPECT(waves_layout_row(0, FORMATION_ROWS) == NULL);
}

static void test_boss_every_fifth_wave(void) {
  for (int w = 1; w <= 20; w++) {
    EXPECT_EQ(waves_get(w).boss, w % BOSS_EVERY == 0);
  }
}

static void test_difficulty_rises(void) {
  WaveInfo first = waves_get(1);
  WaveInfo later = waves_get(9);
  EXPECT(later.step_interval < first.step_interval);
  EXPECT(later.fire_interval < first.fire_interval);
  EXPECT(later.bullets_max >= first.bullets_max);
  EXPECT(waves_get(10).boss_hp > waves_get(5).boss_hp);
}

static void test_layouts_cycle_skipping_bosses(void) {
  /* Waves 1 to 4 use every layout once, and wave 6 starts over. */
  EXPECT_EQ(waves_get(1).layout, 0);
  EXPECT_EQ(waves_get(4).layout, 3 % waves_layout_count());
  EXPECT_EQ(waves_get(6).layout, 4 % waves_layout_count());
}

int main(void) {
  RUN_TEST(test_layouts_are_well_formed);
  RUN_TEST(test_boss_every_fifth_wave);
  RUN_TEST(test_difficulty_rises);
  RUN_TEST(test_layouts_cycle_skipping_bosses);
  return TEST_REPORT();
}
