#include "settings.h"
#include "test.h"

#include <string.h>

static void test_round_trip(void) {
  Settings s = settings_default();
  s.sfx_volume = 3;
  s.beat_volume = 0;
  s.screen_shake = false;
  s.scanlines = false;
  s.fullscreen = true;
  s.difficulty = DIFFICULTY_HARD;
  s.reduce_flashing = true;
  s.colour_blind = true;
  s.outline_shots = true;
  s.touch_size = TOUCH_SIZE_LARGE;
  s.touch_left_handed = true;

  char text[1024];
  EXPECT(settings_format(&s, text, sizeof(text)));
  Settings back = settings_parse(text);
  EXPECT_EQ(back.sfx_volume, 3);
  EXPECT_EQ(back.beat_volume, 0);
  EXPECT(!back.screen_shake);
  EXPECT(!back.scanlines);
  EXPECT(back.fullscreen);
  EXPECT_EQ(back.difficulty, DIFFICULTY_HARD);
  EXPECT(back.reduce_flashing);
  EXPECT(back.colour_blind);
  EXPECT(back.outline_shots);
  EXPECT_EQ(back.touch_size, TOUCH_SIZE_LARGE);
  EXPECT(back.touch_left_handed);
}

static void test_accessibility_defaults(void) {
  Settings d = settings_default();
  EXPECT(d.screen_shake);
  EXPECT(!d.reduce_flashing);
  EXPECT(!d.colour_blind);
  EXPECT(!d.outline_shots);
  EXPECT_EQ(d.touch_size, TOUCH_SIZE_MEDIUM);
  EXPECT(!d.touch_left_handed);
  /* Files from before these settings keep the defaults. */
  Settings old = settings_parse("sfx_volume = 4\n");
  EXPECT_EQ(old.touch_size, TOUCH_SIZE_MEDIUM);
  EXPECT(!old.reduce_flashing);
  Settings bad = settings_parse("touch_size = huge\ncolour_blind = sort of\n");
  EXPECT_EQ(bad.touch_size, TOUCH_SIZE_MEDIUM);
  EXPECT(!bad.colour_blind);
  EXPECT(strcmp(settings_touch_size_name(TOUCH_SIZE_SMALL), "Small") == 0);
}

static void test_bad_values_keep_defaults(void) {
  Settings d = settings_default();
  Settings s = settings_parse("sfx_volume = 99\n"
                              "beat_volume = loud\n"
                              "scanlines = maybe\n"
                              "difficulty = brutal\n"
                              "unknown = 1\n"
                              "no equals sign\n");
  EXPECT_EQ(s.sfx_volume, d.sfx_volume);
  EXPECT_EQ(s.beat_volume, d.beat_volume);
  EXPECT_EQ(s.scanlines, d.scanlines);
  EXPECT_EQ(s.difficulty, d.difficulty);
}

static void test_spaces_and_crlf(void) {
  Settings s = settings_parse("  sfx_volume=2\r\nfullscreen =  true \r\n");
  EXPECT_EQ(s.sfx_volume, 2);
  EXPECT(s.fullscreen);
}

static void test_old_music_volume_name(void) {
  Settings s = settings_parse("music_volume = 2\n");
  EXPECT_EQ(s.beat_volume, 2);
}

static void test_keys_round_trip(void) {
  Settings s = settings_default();
  settings_bind(&s, BIND_FIRE, 0, 70);
  settings_bind(&s, BIND_PAUSE, 3, 81);
  settings_bind(&s, BIND_LEFT, 1, 0);

  char text[1024];
  EXPECT(settings_format(&s, text, sizeof(text)));
  Settings back = settings_parse(text);
  EXPECT(memcmp(back.keys, s.keys, sizeof(KeyBindings)) == 0);
}

static void test_bind_moves_a_key(void) {
  Settings s = settings_default();
  int fire = s.keys[BIND_FIRE][0];
  settings_bind(&s, BIND_PAUSE, 1, fire);
  EXPECT_EQ(s.keys[BIND_FIRE][0], 0);
  EXPECT_EQ(s.keys[BIND_PAUSE][1], fire);
  EXPECT_EQ(settings_binding_for(&s, fire), (int)BIND_PAUSE);
  EXPECT_EQ(settings_binding_for(&s, 0), -1);

  /* Out of range slots and bindings are ignored. */
  Settings before = s;
  settings_bind(&s, BIND_FIRE, SETTINGS_KEYS, 70);
  settings_bind(&s, BIND_COUNT, 0, 70);
  EXPECT(memcmp(before.keys, s.keys, sizeof(KeyBindings)) == 0);
}

static void test_bad_keys_keep_defaults(void) {
  Settings d = settings_default();
  Settings s = settings_parse("keys_fire = space\n"
                              "keys_left = 1 2 3 4 5\n"
                              "keys_right = 99999\n"
                              "keys_jump = 32\n");
  EXPECT(memcmp(s.keys, d.keys, sizeof(KeyBindings)) == 0);

  s = settings_parse("keys_pause =\n");
  for (int k = 0; k < SETTINGS_KEYS; k++) {
    EXPECT_EQ(s.keys[BIND_PAUSE][k], 0);
  }
}

static void test_small_buffer(void) {
  Settings s = settings_default();
  char text[8];
  EXPECT(!settings_format(&s, text, sizeof(text)));
}

int main(void) {
  RUN_TEST(test_round_trip);
  RUN_TEST(test_accessibility_defaults);
  RUN_TEST(test_bad_values_keep_defaults);
  RUN_TEST(test_spaces_and_crlf);
  RUN_TEST(test_old_music_volume_name);
  RUN_TEST(test_keys_round_trip);
  RUN_TEST(test_bind_moves_a_key);
  RUN_TEST(test_bad_keys_keep_defaults);
  RUN_TEST(test_small_buffer);
  return TEST_REPORT();
}
