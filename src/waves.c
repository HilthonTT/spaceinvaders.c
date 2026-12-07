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
    /* From wave 11: a diamond, its brutes in the middle. */
    {
        "....AAA....",
        "..BBAAABB..",
        "BBBCCCCCBBB",
        "..BBCCCBB..",
        "....CCC....",
    },
    /* From wave 11: two wings closing in, with nothing in the middle to
       hide behind. */
    {
        "AAA.....AAA",
        "BBBB...BBBB",
        "CCBBB.BBBCC",
        "CCCB...BCCC",
        "CCC.....CCC",
    },
};

enum {
  LAYOUT_COUNT = (int)(sizeof(LAYOUTS) / sizeof(LAYOUTS[0])),
  /* The layouts of the first ten waves. */
  EARLY_LAYOUTS = 4,
  /* Waves to a tier: the difficulty levels off after the first, and each
     later one brings something new. */
  TIER_WAVES = 10,
};

const char *waves_news(int wave, Difficulty difficulty) {
  if (wave < 2) {
    return NULL;
  }
  WaveInfo now = waves_get(wave, difficulty);
  WaveInfo before = waves_get(wave - 1, difficulty);
  if (now.boss) {
    return NULL;
  }
  int tier = (wave - 1) / TIER_WAVES;
  if (tier >= 3 && (wave - 1) % TIER_WAVES == 0) {
    return tier - 2 <= 4 ? "New: the hive marches and fires faster" : NULL;
  }
  if (now.dart_hp > before.dart_hp || now.dive_shots > before.dive_shots) {
    return "New: armoured darts, and divers fire twice";
  }
  if (now.brutes_dive && !before.brutes_dive) {
    return "New: brutes dive too, and two new formations";
  }
  if (now.crab_spread > 0.0f && before.crab_spread <= 0.0f) {
    return "New: crabs fire three-way spreads";
  }
  if (now.brute_hp > before.brute_hp) {
    return "New: brutes on the front row are armoured";
  }
  if (now.dive_interval > 0.0f && before.dive_interval <= 0.0f) {
    return "New: aliens break formation and dive";
  }
  return NULL;
}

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

const char *waves_boss_name(BossKind kind) {
  return kind == BOSS_DREADNOUGHT ? "Dreadnought" : "Hive Queen";
}

WaveInfo waves_get(int wave, Difficulty difficulty) {
  if (wave < 1) {
    wave = 1;
  }

  /* Difficulty rises each wave and levels off. */
  int level = wave - 1;
  int capped = level < 10 ? level : 10;
  int bosses_before = level / BOSS_EVERY;
  int tier = level / TIER_WAVES;
  int layouts = tier >= 1 ? LAYOUT_COUNT : EARLY_LAYOUTS;

  WaveInfo info = {
      .boss = wave % BOSS_EVERY == 0,
      .boss_kind =
          (wave / BOSS_EVERY + 1) % 2 == 0 ? BOSS_QUEEN : BOSS_DREADNOUGHT,
      .layout = (level - bosses_before) % layouts,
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
      .brutes_dive = tier >= 1,
      .dart_hp = tier >= 2 ? 2 : 1,
      .dive_shots = tier >= 2 ? 2 : 1,
  };

  /* From wave 31 the hive speeds up again every ten waves, up to a
     point. */
  if (tier >= 3) {
    int faster = tier - 2 < 4 ? tier - 2 : 4;
    float f = powf(0.92f, (float)faster);
    info.step_interval *= f;
    info.fire_interval *= f;
    info.bullets_max += faster;
  }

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
