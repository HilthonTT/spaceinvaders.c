#ifndef SPACEINVADERS_GAME_H
#define SPACEINVADERS_GAME_H

/* The rules of the game, without drawing or sound: the player's ship, the
   alien formation, bullets, bunkers, the mothership, bosses, power-ups,
   scoring and waves. Positions are in pixels of the FIELD_WIDTH by
   FIELD_HEIGHT playfield, y down. */

#include "rng.h"
#include "waves.h"

#include <stdbool.h>
#include <stdint.h>

enum {
  FIELD_WIDTH = 384,
  FIELD_HEIGHT = 240,

  /* Spacing of the formation grid. */
  CELL_WIDTH = 24,
  CELL_HEIGHT = 18,

  /* Top of the player's ship, which is 16 pixels square. */
  PLAYER_Y = 206,
  /* Ships at the start on normal; see game_start_lives. */
  START_LIVES = 3,
  LIVES_MAX = 6,
  EXTRA_LIFE_EVERY = 5000,

  BUNKER_COUNT = 4,
  BUNKER_WIDTH = 32,
  BUNKER_HEIGHT = 20,
  BUNKER_Y = 170,

  /* The mothership's centre line. */
  UFO_Y = 30,

  PLAYER_BULLETS_MAX = 12,
  ALIEN_BULLETS_MAX = 48,
  POWERUPS_MAX = 6,
  GAME_EVENTS_MAX = 96,
};

typedef struct {
  float x;
  float y;
  float w;
  float h;
} Box;

bool box_overlap(Box a, Box b);

typedef enum {
  /* Top tier, 30 points, fires zigzag bolts. */
  ALIEN_DART,
  /* 20 points, fires small plasma. */
  ALIEN_CRAB,
  /* 10 points, fires heavy plasma. */
  ALIEN_BRUTE,
  ALIEN_KIND_COUNT,
} AlienKind;

typedef enum {
  ALIEN_EMPTY,
  /* Warping in at the start of a wave; cannot be hit yet. */
  ALIEN_SPAWNING,
  ALIEN_ALIVE,
  /* Shot and playing its death animation; no longer counts. */
  ALIEN_DYING,
} AlienState;

typedef struct {
  AlienKind kind;
  AlienState state;
  /* Seconds into the spawn or death animation. Negative while waiting to
     spawn. */
  float timer;
} Alien;

typedef struct {
  /* Top-left of the grid. */
  float x;
  float y;
  /* 1 marching right, -1 left. */
  int dir;
  float step_timer;
  /* March steps taken, for the walk animation and the beat. */
  int steps;
  int alive;
  int total;
  float fire_timer;
} Formation;

typedef enum {
  BULLET_PLAYER,
  BULLET_ZIGZAG,
  BULLET_PLASMA,
  BULLET_HEAVY,
  BULLET_BOSS,
} BulletKind;

typedef struct {
  bool active;
  BulletKind kind;
  float x;
  float y;
  float vx;
  float vy;
  float age;
} Bullet;

typedef enum {
  POWER_RAPID,
  POWER_SPREAD,
  POWER_SHIELD,
  POWER_LIFE,
  POWER_COUNT,
} PowerKind;

typedef struct {
  bool active;
  PowerKind kind;
  float x;
  float y;
  float age;
} Powerup;

typedef struct {
  /* Centre of the ship. */
  float x;
  /* Last movement, -1 to 1, for banking the sprite. */
  float move;
  int lives;
  float cooldown;
  /* Seconds left of the explosion after a hit; 0 while flying. */
  float dead_timer;
  float invulnerable;
  /* Seconds left of each power-up. */
  float rapid;
  float spread;
  float shield;
} Player;

typedef struct {
  /* Solid pixels, eroded by hits. */
  unsigned char cells[BUNKER_HEIGHT][BUNKER_WIDTH];
  float x;
  float y;
  /* Changes whenever cells change, so drawing can cache the bunker. */
  unsigned version;
} Bunker;

typedef struct {
  bool active;
  /* Centre. */
  float x;
  float dir;
  /* Seconds until the next one flies over. */
  float timer;
  /* Seconds into the death animation; 0 while flying. */
  float dying;
  int points;
} Ufo;

typedef struct {
  bool active;
  /* Centre. */
  float x;
  float y;
  float t;
  /* How far through its side to side weave, in radians. */
  float phase;
  int hp;
  int hp_max;
  float burst_timer;
  float fan_timer;
  /* Seconds left of the white flash after a hit. */
  float flash;
  /* Seconds into the death sequence; 0 while fighting. */
  float dying;
} Boss;

typedef enum {
  /* Aliens warp in and the wave banner shows. */
  PHASE_WAVE_INTRO,
  PHASE_PLAYING,
  /* Everything is dead; a short pause before the next wave. */
  PHASE_WAVE_CLEAR,
  /* The warning before a boss arrives. */
  PHASE_BOSS_WARNING,
  PHASE_GAME_OVER,
} GamePhase;

typedef enum {
  EVENT_PLAYER_SHOOT,
  EVENT_ALIEN_SHOOT,
  /* value: the alien kind. */
  EVENT_ALIEN_KILLED,
  EVENT_PLAYER_HIT,
  EVENT_SHIELD_HIT,
  EVENT_BUNKER_HIT,
  EVENT_BULLETS_CLASH,
  EVENT_UFO_APPEAR,
  /* value: the points scored. */
  EVENT_UFO_KILLED,
  EVENT_UFO_GONE,
  /* value: the power kind. */
  EVENT_POWERUP_TAKEN,
  /* value: which of the four beat notes. */
  EVENT_MARCH_STEP,
  EVENT_WAVE_START,
  /* value: the bonus scored. */
  EVENT_WAVE_CLEAR,
  EVENT_BOSS_WARNING,
  EVENT_BOSS_HIT,
  EVENT_BOSS_KILLED,
  EVENT_EXTRA_LIFE,
  EVENT_GAME_OVER,
  /* The formation reached the ground. */
  EVENT_INVADED,
} GameEventType;

typedef struct {
  GameEventType type;
  float x;
  float y;
  int value;
} GameEvent;

typedef struct {
  /* -1 (left) to 1 (right). */
  float move;
  /* Held: the ship fires whenever it can. */
  bool fire;
} GameInput;

typedef struct {
  GamePhase phase;
  /* Seconds into the current phase. */
  float phase_time;
  int wave;
  Difficulty difficulty;
  WaveInfo info;
  int score;
  int next_life_score;
  /* Seconds of play, not counting pauses. */
  float time;
  Rng rng;

  Player player;
  Alien aliens[FORMATION_ROWS][FORMATION_COLUMNS];
  Formation formation;
  Bullet player_bullets[PLAYER_BULLETS_MAX];
  Bullet alien_bullets[ALIEN_BULLETS_MAX];
  Bunker bunkers[BUNKER_COUNT];
  Ufo ufo;
  Boss boss;
  Powerup powerups[POWERUPS_MAX];

  /* What happened during the last game_update, for sound and effects. */
  GameEvent events[GAME_EVENTS_MAX];
  int event_count;

  /* For the end of game summary. */
  int shots;
  int hits;
  int kills;
  int bosses_beaten;
  int ufos_downed;
} Game;

/* Starts a new game at wave start_wave (1 for a normal game). */
void game_init(Game *game, uint32_t seed, int start_wave,
               Difficulty difficulty);

/* Ships at the start: 4 on easy, 3 on normal and 2 on hard. */
int game_start_lives(Difficulty difficulty);

/* Advances the game dt seconds. Clears and refills game->events. */
void game_update(Game *game, GameInput input, float dt);

/* Seconds each phase lasts. */
float game_phase_length(GamePhase phase);

int game_alien_points(AlienKind kind);

/* Centre of the formation cell at row, col. */
float game_cell_x(const Game *game, int col);
float game_cell_y(const Game *game, int row);

/* Hit box of the alien at row, col. */
Box game_alien_box(const Game *game, int row, int col);

Box game_player_box(const Game *game);

Box game_bullet_box(const Bullet *bullet);

Box game_ufo_box(const Game *game);

Box game_boss_box(const Game *game);

/* Where the boss's centre will be after seconds more of weaving, for
   leading shots. */
float game_boss_x_ahead(const Game *game, float seconds);

/* Points for each hit on the boss. */
enum { BOSS_HIT_POINTS = 10 };

Box game_powerup_box(const Powerup *powerup);

/* Whether the player's ship is flying, rather than exploding or gone. */
bool game_player_flying(const Game *game);

/* Seconds a power-up lasts once picked up. */
float game_power_duration(PowerKind kind);

const char *game_power_name(PowerKind kind);

/* Hits divided by shots, 0 to 1. */
float game_accuracy(const Game *game);

/* Lowest point of the living formation, or 0 if none are alive. */
float game_formation_bottom(const Game *game);

/* Cheats for tests and recordings. */
void game_give_power(Game *game, PowerKind kind);
void game_kill_all_aliens(Game *game);

#endif
