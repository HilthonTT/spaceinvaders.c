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
    EXPECT_EQ(waves_get(w, DIFFICULTY_NORMAL).boss, w % BOSS_EVERY == 0);
  }
}

static void test_difficulty_rises(void) {
  WaveInfo first = waves_get(1, DIFFICULTY_NORMAL);
  WaveInfo later = waves_get(9, DIFFICULTY_NORMAL);
  EXPECT(later.step_interval < first.step_interval);
  EXPECT(later.fire_interval < first.fire_interval);
  EXPECT(later.bullets_max >= first.bullets_max);
  EXPECT(waves_get(10, DIFFICULTY_NORMAL).boss_hp >
         waves_get(5, DIFFICULTY_NORMAL).boss_hp);
}

static void test_difficulty_levels(void) {
  for (int w = 1; w <= 12; w++) {
    WaveInfo easy = waves_get(w, DIFFICULTY_EASY);
    WaveInfo normal = waves_get(w, DIFFICULTY_NORMAL);
    WaveInfo hard = waves_get(w, DIFFICULTY_HARD);
    EXPECT(easy.step_interval > normal.step_interval);
    EXPECT(hard.step_interval < normal.step_interval);
    EXPECT(easy.fire_interval > normal.fire_interval);
    EXPECT(hard.fire_interval < normal.fire_interval);
    EXPECT(easy.bullets_max <= normal.bullets_max && easy.bullets_max >= 2);
    EXPECT(hard.bullets_max > normal.bullets_max);
    EXPECT(easy.boss_hp < normal.boss_hp && hard.boss_hp > normal.boss_hp);
    /* The same waves, only harder or easier. */
    EXPECT_EQ(easy.boss, normal.boss);
    EXPECT_EQ(hard.layout, normal.layout);
  }
}

static void test_layouts_cycle_skipping_bosses(void) {
  /* Waves 1 to 4 use every layout once, and wave 6 starts over. */
  EXPECT_EQ(waves_get(1, DIFFICULTY_NORMAL).layout, 0);
  EXPECT_EQ(waves_get(4, DIFFICULTY_NORMAL).layout, 3 % waves_layout_count());
  EXPECT_EQ(waves_get(6, DIFFICULTY_NORMAL).layout, 4 % waves_layout_count());
}

static void test_new_threats_arrive_in_turn(void) {
  WaveInfo w1 = waves_get(1, DIFFICULTY_NORMAL);
  WaveInfo w2 = waves_get(2, DIFFICULTY_NORMAL);
  WaveInfo w4 = waves_get(4, DIFFICULTY_NORMAL);
  WaveInfo w12 = waves_get(12, DIFFICULTY_NORMAL);
  EXPECT_EQ(w1.dive_interval, 0.0f);
  EXPECT_EQ(w1.divers_max, 0);
  EXPECT(w2.dive_interval > 0.0f);
  EXPECT(w2.divers_max >= 1);
  EXPECT(w12.dive_interval < w2.dive_interval);
  EXPECT(w12.divers_max > w2.divers_max);
  EXPECT_EQ(w1.brute_hp, 1);
  EXPECT_EQ(waves_get(3, DIFFICULTY_NORMAL).brute_hp, 2);
  EXPECT_EQ(waves_get(3, DIFFICULTY_EASY).brute_hp, 1);
  EXPECT_EQ(w2.crab_spread, 0.0f);
  EXPECT(w4.crab_spread > 0.0f);
  EXPECT(waves_get(6, DIFFICULTY_EASY).dive_interval >
         waves_get(6, DIFFICULTY_HARD).dive_interval);
}

int main(void) {
  RUN_TEST(test_layouts_are_well_formed);
  RUN_TEST(test_boss_every_fifth_wave);
  RUN_TEST(test_difficulty_rises);
  RUN_TEST(test_difficulty_levels);
  RUN_TEST(test_layouts_cycle_skipping_bosses);
  RUN_TEST(test_new_threats_arrive_in_turn);
  return TEST_REPORT();
}
