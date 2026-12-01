#include "waves.h"

#include <math.h>
#include <stddef.h>

static const char *const LAYOUTS[][FORMATION_ROWS] = {
    /* The classic block. */
    {
        "AAAAAAAAAAA",
        "BBBBBBBBBBB",
        "BBBBBBBBBBB",
        "CCCCCCCCCCC",
        "CCCCCCCCCCC",
    },
    /* A chevron pointing at the player. */
    {
        "A.........A",
        "BA.......AB",
        "BBA.....ABB",
        "CBBA...ABBC",
        "CCCBA.ABCCC",
    },
    /* A fortress with a hard core. */
    {
        "AA.AAAAA.AA",
        "BB.BBBBB.BB",
        "CCCCAAACCCC",
        "CCCCBBBCCCC",
        "C.C.C.C.C.C",
    },
    /* A checkerboard that hides gaps. */
    {
        "A.A.A.A.A.A",
        ".B.B.B.B.B.",
        "B.B.B.B.B.B",
        ".C.C.C.C.C.",
        "CCCCCCCCCCC",
    },
};

enum { LAYOUT_COUNT = (int)(sizeof(LAYOUTS) / sizeof(LAYOUTS[0])) };

int waves_layout_count(void) {
  return LAYOUT_COUNT;
}

const char *waves_layout_row(int layout, int row) {
  if (layout < 0 || layout >= LAYOUT_COUNT || row < 0 ||
      row >= FORMATION_ROWS) {
    return NULL;
  }
  return LAYOUTS[layout][row];
}

WaveInfo waves_get(int wave) {
  if (wave < 1) {
    wave = 1;
  }

  /* Difficulty rises each wave and levels off. */
  int level = wave - 1;
  int capped = level < 10 ? level : 10;
  int bosses_before = level / BOSS_EVERY;

  WaveInfo info = {
      .boss = wave % BOSS_EVERY == 0,
      .layout = (level - bosses_before) % LAYOUT_COUNT,
      .start_y = 40.0f + (float)(level % BOSS_EVERY) * 6.0f,
      .step_interval = fmaxf(0.55f - 0.035f * (float)capped, 0.2f),
      .fire_interval = fmaxf(1.1f - 0.07f * (float)capped, 0.4f),
      .bullets_max = 3 + capped / 2,
      .boss_hp = 40 + 25 * bosses_before,
  };
  return info;
}
