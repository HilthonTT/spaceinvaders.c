#include "settings.h"
#include "test.h"

#include <string.h>

static void test_round_trip(void) {
  Settings s = settings_default();
  s.sfx_volume = 3;
  s.music_volume = 0;
  s.screen_shake = false;
  s.scanlines = false;
  s.fullscreen = true;

  char text[256];
  EXPECT(settings_format(&s, text, sizeof(text)));
  Settings back = settings_parse(text);
  EXPECT_EQ(back.sfx_volume, 3);
  EXPECT_EQ(back.music_volume, 0);
  EXPECT(!back.screen_shake);
  EXPECT(!back.scanlines);
  EXPECT(back.fullscreen);
}

static void test_bad_values_keep_defaults(void) {
  Settings d = settings_default();
  Settings s = settings_parse("sfx_volume = 99\n"
                              "music_volume = loud\n"
                              "scanlines = maybe\n"
                              "unknown = 1\n"
                              "no equals sign\n");
  EXPECT_EQ(s.sfx_volume, d.sfx_volume);
  EXPECT_EQ(s.music_volume, d.music_volume);
  EXPECT_EQ(s.scanlines, d.scanlines);
}

static void test_spaces_and_crlf(void) {
  Settings s = settings_parse("  sfx_volume=2\r\nfullscreen =  true \r\n");
  EXPECT_EQ(s.sfx_volume, 2);
  EXPECT(s.fullscreen);
}

static void test_small_buffer(void) {
  Settings s = settings_default();
  char text[8];
  EXPECT(!settings_format(&s, text, sizeof(text)));
}

int main(void) {
  RUN_TEST(test_round_trip);
  RUN_TEST(test_bad_values_keep_defaults);
  RUN_TEST(test_spaces_and_crlf);
  RUN_TEST(test_small_buffer);
  return TEST_REPORT();
}
