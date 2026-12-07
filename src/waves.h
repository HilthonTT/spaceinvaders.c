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

/* The bosses take turns: the Hive Queen on wave 5, the Dreadnought on
   wave 10, the Queen again on 15, and so on. */
typedef enum {
  /* Weaves side to side firing aimed bursts and wide fans. */
  BOSS_QUEEN,
  /* A giant mothership that sweeps across, bombing as it goes and dropping
     curtains of shots with one gap in them. */
  BOSS_DREADNOUGHT,
  BOSS_KIND_COUNT,
} BossKind;

/* "Hive Queen" or "Dreadnought". */
const char *waves_boss_name(BossKind kind);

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
  BossKind boss_kind;
  int boss_hp;
  /* Seconds between aliens breaking formation to dive at the player, on
     average; 0 for none. */
  float dive_interval;
  /* Most aliens diving at once. */
  int divers_max;
  /* Shots a brute on the front row takes; the others take one. */
  int brute_hp;
  /* Chance that a crab fires a three-way spread instead of one shot. */
  float crab_spread;
  /* Whether brutes break formation too, not only darts and crabs. */
  bool brutes_dive;
  /* Shots a dart on the top row takes. */
  int dart_hp;
  /* Shots a diving alien fires on its way down. */
  int dive_shots;
} WaveInfo;

/* Easy slows the march, the alien fire and the dives, and weakens the
   bosses; hard does the opposite. Dives start on wave 2, armoured brutes
   on wave 3 (wave 6 on easy) and crab spreads on wave 4. The difficulty
   levels off at wave 11, and from there every ten waves bring something
   new: two more formations and diving brutes on wave 11, armoured darts
   and divers that fire twice on wave 21, and from wave 31 a faster hive
   every ten waves. */
WaveInfo waves_get(int wave, Difficulty difficulty);

/* What is new on a wave, to announce as it starts, or NULL. */
const char *waves_news(int wave, Difficulty difficulty);

/* Every layout. Waves up to 10 use only the first four. */
int waves_layout_count(void);

/* Row row of a layout, FORMATION_COLUMNS characters: 'A' dart (top tier),
   'B' crab, 'C' brute, '.' empty. */
const char *waves_layout_row(int layout, int row);

#endif
