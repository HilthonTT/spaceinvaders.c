#include "highscores.h"
#include "test.h"

#include <string.h>

static void test_default_table_is_full_and_sorted(void) {
  HighScores t = highscores_default();
  EXPECT_EQ(t.count, HIGHSCORES_MAX);
  for (int i = 1; i < t.count; i++) {
    EXPECT(t.entries[i - 1].score >= t.entries[i].score);
  }
}

static void test_rank(void) {
  HighScores t = highscores_default();
  EXPECT_EQ(highscores_rank(&t, 999999), 0);
  EXPECT_EQ(highscores_rank(&t, 1), -1);
  EXPECT_EQ(highscores_rank(&t, 0), -1);
  /* A tie ranks below the score already there. */
  int at = t.entries[3].score;
  EXPECT_EQ(highscores_rank(&t, at), 4);
}

static void test_insert_drops_lowest(void) {
  HighScores t = highscores_default();
  int lowest = t.entries[HIGHSCORES_MAX - 1].score;
  EXPECT_EQ(highscores_insert(&t, "new", 4500, 5, DIFFICULTY_NORMAL), 1);
  EXPECT_EQ(t.count, HIGHSCORES_MAX);
  EXPECT(strcmp(t.entries[1].name, "NEW") == 0);
  EXPECT_EQ(t.entries[1].wave, 5);
  EXPECT(t.entries[HIGHSCORES_MAX - 1].score > lowest);
}

static void test_names_are_cleaned(void) {
  HighScores t = {0};
  highscores_insert(&t, "a!", 10, 1, DIFFICULTY_NORMAL);
  highscores_insert(&t, "toolong", 20, 1, DIFFICULTY_NORMAL);
  EXPECT(strcmp(t.entries[0].name, "TOO") == 0);
  EXPECT(strcmp(t.entries[1].name, "A--") == 0);
}

static void test_round_trip(void) {
  HighScores t = highscores_default();
  highscores_insert(&t, "HAN", 12345, 9, DIFFICULTY_NORMAL);
  highscores_insert(&t, "EZY", 6000, 7, DIFFICULTY_EASY);
  highscores_insert(&t, "HRD", 5500, 6, DIFFICULTY_HARD);
  char text[1024];
  EXPECT(highscores_format(&t, text, sizeof(text)));

  HighScores back;
  EXPECT(highscores_parse(&back, text));
  EXPECT_EQ(back.count, t.count);
  for (int i = 0; i < t.count; i++) {
    EXPECT(strcmp(back.entries[i].name, t.entries[i].name) == 0);
    EXPECT_EQ(back.entries[i].score, t.entries[i].score);
    EXPECT_EQ(back.entries[i].wave, t.entries[i].wave);
    EXPECT_EQ(back.entries[i].difficulty, t.entries[i].difficulty);
  }
}

static void test_parse_rejects_garbage(void) {
  HighScores t;
  EXPECT(!highscores_parse(&t, "hello\nworld\n"));
  EXPECT_EQ(t.count, 0);
  EXPECT(highscores_parse(&t, "junk\nABC 100 2\nXYZ -5 1\n"));
  EXPECT_EQ(t.count, 1);
}

static void test_parse_reads_line_by_line(void) {
  HighScores t;
  /* A blank line must not make the next entry count twice. */
  EXPECT(highscores_parse(&t, "ABC 100 2\n\nXYZ 50 1\n"));
  EXPECT_EQ(t.count, 2);
  /* A line missing its wave must not borrow numbers from the next. */
  EXPECT(highscores_parse(&t, "ABC 100\n50 1\nXYZ 70 3\n"));
  EXPECT_EQ(t.count, 1);
  EXPECT(strcmp(t.entries[0].name, "XYZ") == 0);
  EXPECT(highscores_parse(&t, "ABC 100 2\r\nXYZ 50 1"));
  EXPECT_EQ(t.count, 2);
}

static void test_difficulty_is_optional(void) {
  HighScores t;
  /* Files from before difficulties, and unknown names, read as normal. */
  EXPECT(highscores_parse(&t, "ABC 100 2\nDEF 90 2 hard\nGHI 80 1 wild\n"));
  EXPECT_EQ(t.count, 3);
  EXPECT_EQ(t.entries[0].difficulty, DIFFICULTY_NORMAL);
  EXPECT_EQ(t.entries[1].difficulty, DIFFICULTY_HARD);
  EXPECT_EQ(t.entries[2].difficulty, DIFFICULTY_NORMAL);
}

int main(void) {
  RUN_TEST(test_default_table_is_full_and_sorted);
  RUN_TEST(test_rank);
  RUN_TEST(test_insert_drops_lowest);
  RUN_TEST(test_names_are_cleaned);
  RUN_TEST(test_round_trip);
  RUN_TEST(test_parse_rejects_garbage);
  RUN_TEST(test_parse_reads_line_by_line);
  RUN_TEST(test_difficulty_is_optional);
  return TEST_REPORT();
}
