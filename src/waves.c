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

const char *waves_difficulty_name(Difficulty difficulty) {
  switch (difficulty) {
  case DIFFICULTY_EASY:
    return "Easy";
  case DIFFICULTY_HARD:
    return "Hard";
  case DIFFICULTY_NORMAL:
  case DIFFICULTY_COUNT:
    break;
  }
  return "Normal";
}

WaveInfo waves_get(int wave, Difficulty difficulty) {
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
      .dive_interval =
          wave >= 2 ? fmaxf(7.0f - 0.5f * (float)capped, 2.5f) : 0.0f,
      .divers_max = wave >= 2 ? 1 + capped / 4 : 0,
      .brute_hp = wave >= 3 ? 2 : 1,
      .crab_spread =
          wave >= 4 ? fminf(0.1f + 0.03f * (float)capped, 0.3f) : 0.0f,
  };

  switch (difficulty) {
  case DIFFICULTY_EASY:
    info.step_interval *= 1.2f;
    info.fire_interval *= 1.5f;
    info.bullets_max = info.bullets_max > 2 ? info.bullets_max - 1 : 2;
    info.boss_hp = info.boss_hp * 3 / 4;
    info.dive_interval *= 1.5f;
    info.brute_hp = wave >= 6 ? 2 : 1;
    info.crab_spread *= 0.5f;
    break;
  case DIFFICULTY_HARD:
    info.step_interval *= 0.85f;
    info.fire_interval *= 0.7f;
    info.bullets_max += 2;
    info.boss_hp = info.boss_hp * 5 / 4;
    info.dive_interval *= 0.7f;
    info.divers_max += wave >= 2 ? 1 : 0;
    break;
  case DIFFICULTY_NORMAL:
  case DIFFICULTY_COUNT:
    break;
  }
  return info;
}
