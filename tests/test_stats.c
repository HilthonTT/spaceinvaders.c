#include "stats.h"
#include "test.h"

#include <limits.h>
#include <string.h>

static Game game;

static void finished_game(int wave, int score) {
  game_init(&game, 1, 1, DIFFICULTY_NORMAL);
  game.wave = wave;
  game.score = score;
  game.kills = 40;
  game.ufos_downed = 1;
  game.bosses_beaten = 0;
  game.shots = 100;
  game.hits = 45;
  game.time = 125.7f;
}

static void test_record_adds_up(void) {
  Stats s = {0};
  finished_game(3, 1200);
  stats_record(&s, &game, true);
  finished_game(2, 800);
  stats_record(&s, &game, true);

  EXPECT_EQ(s.games, 2);
  EXPECT_EQ(s.best_wave, 3);
  EXPECT_EQ(s.total_score, 2000);
  EXPECT_EQ(s.aliens, 80);
  EXPECT_EQ(s.motherships, 2);
  EXPECT_EQ(s.shots, 200);
  EXPECT_EQ(s.hits, 90);
  EXPECT_EQ(s.seconds, 250);
}

static void test_best_wave_only_from_the_start(void) {
  Stats s = {0};
  finished_game(12, 500);
  stats_record(&s, &game, false);
  EXPECT_EQ(s.best_wave, 0);
  EXPECT_EQ(s.games, 1);
}

static void test_totals_stop_at_the_top(void) {
  Stats s = {.total_score = INT_MAX - 10};
  finished_game(1, 500);
  stats_record(&s, &game, true);
  EXPECT_EQ(s.total_score, INT_MAX);
}

static void test_round_trip(void) {
  Stats s = {0};
  finished_game(7, 4321);
  game.bosses_beaten = 1;
  stats_record(&s, &game, true);

  char text[512];
  EXPECT(stats_format(&s, text, sizeof(text)));
  Stats back = stats_parse(text);
  EXPECT(memcmp(&back, &s, sizeof(s)) == 0);
}

static void test_bad_lines_are_ignored(void) {
  Stats s = stats_parse("games = 4\n"
                        "aliens = -3\n"
                        "shots = many\n"
                        "unknown = 9\n"
                        "# hits = 5\n"
                        "  seconds=60 \r\n");
  EXPECT_EQ(s.games, 4);
  EXPECT_EQ(s.aliens, 0);
  EXPECT_EQ(s.shots, 0);
  EXPECT_EQ(s.hits, 0);
  EXPECT_EQ(s.seconds, 60);
}

static void test_small_buffer(void) {
  Stats s = {0};
  char text[8];
  EXPECT(!stats_format(&s, text, sizeof(text)));
}

static void test_best_combo_is_kept(void) {
  Stats s = {0};
  finished_game(3, 1200);
  game.best_combo = 30;
  stats_record(&s, &game, true);
  game.best_combo = 12;
  stats_record(&s, &game, true);
  EXPECT_EQ(s.best_combo, 30);
}

static void test_daily_best(void) {
  Stats s = {0};
  EXPECT(stats_record_daily(&s, 20261205, 900));
  EXPECT(!stats_record_daily(&s, 20261205, 500));
  EXPECT_EQ(s.daily_best, 900);
  EXPECT(stats_record_daily(&s, 20261205, 1500));
  EXPECT_EQ(s.daily_best, 1500);
  /* A new day starts over, even with a lower score. */
  EXPECT(stats_record_daily(&s, 20261206, 100));
  EXPECT_EQ(s.daily_date, 20261206);
  EXPECT_EQ(s.daily_best, 100);

  char text[512];
  EXPECT(stats_format(&s, text, sizeof(text)));
  Stats back = stats_parse(text);
  EXPECT_EQ(back.daily_date, 20261206);
  EXPECT_EQ(back.daily_best, 100);
}

int main(void) {
  RUN_TEST(test_record_adds_up);
  RUN_TEST(test_best_wave_only_from_the_start);
  RUN_TEST(test_totals_stop_at_the_top);
  RUN_TEST(test_round_trip);
  RUN_TEST(test_bad_lines_are_ignored);
  RUN_TEST(test_small_buffer);
  RUN_TEST(test_best_combo_is_kept);
  RUN_TEST(test_daily_best);
  return TEST_REPORT();
}
