#ifndef SPACEINVADERS_WAVES_H
#define SPACEINVADERS_WAVES_H

#include <stdbool.h>

enum {
  FORMATION_COLUMNS = 11,
  FORMATION_ROWS = 5,
  /* Every fifth wave is a boss fight instead of a formation. */
  BOSS_EVERY = 5,
};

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

WaveInfo waves_get(int wave);

int waves_layout_count(void);

/* Row row of a layout, FORMATION_COLUMNS characters: 'A' dart (top tier),
   'B' crab, 'C' brute, '.' empty. */
const char *waves_layout_row(int layout, int row);

#endif
