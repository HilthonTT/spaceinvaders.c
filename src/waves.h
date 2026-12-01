#ifndef SPACEINVADERS_WAVES_H
#define SPACEINVADERS_WAVES_H

#include <stdbool.h>

enum {
  FORMATION_COLUMNS = 11,
  FORMATION_ROWS = 5,
  /* Every fifth wave is a boss fight instead of a formation. */
  BOSS_EVERY = 5,
};

/* How hard the whole game is, chosen in the settings. */
typedef enum {
  DIFFICULTY_EASY,
  DIFFICULTY_NORMAL,
  DIFFICULTY_HARD,
  DIFFICULTY_COUNT,
} Difficulty;

/* "Easy", "Normal" or "Hard". */
const char *waves_difficulty_name(Difficulty difficulty);

/* What one wave looks like and how hard it is. Waves count from 1. */
typedef struct {
  bool boss;
  /* Which formation layout, for waves that are not boss fights. */
  int layout;
  /* Top of the formation when it arrives; later waves start lower. */
  float start_y;
  /* Seconds between march steps with the whole formation alive. The
     formation speeds up as it thins out. */
  float step_interval;
  /* Seconds between alien shots, on average. */
  float fire_interval;
  /* Most alien bullets on screen at once. */
  int bullets_max;
  /* For boss fights. */
  int boss_hp;
} WaveInfo;

/* Easy slows the march and the alien fire and weakens the Hive Queen;
   hard does the opposite. */
WaveInfo waves_get(int wave, Difficulty difficulty);

int waves_layout_count(void);

/* Row row of a layout, FORMATION_COLUMNS characters: 'A' dart (top tier),
   'B' crab, 'C' brute, '.' empty. */
const char *waves_layout_row(int layout, int row);

#endif
