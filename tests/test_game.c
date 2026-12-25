#include "game.h"
#include "test.h"

#include <math.h>
#include <string.h>

static const float DT = 1.0f / 60.0f;
static const GameInput IDLE = {0.0f, false};

static Game game;

static int frames(float seconds) {
  return (int)ceilf(seconds / DT);
}

static void run(Game *g, GameInput in, float seconds) {
  for (int i = 0; i < frames(seconds); i++) {
    game_update(g, in, DT);
  }
}

static bool saw_event(const Game *g, GameEventType type) {
  for (int i = 0; i < g->event_count; i++) {
    if (g->events[i].type == type) {
      return true;
    }
  }
  return false;
}

/* Runs until an event happens, for at most seconds. */
static bool run_until(Game *g, GameInput in, GameEventType type,
                      float seconds) {
  for (int i = 0; i < frames(seconds); i++) {
    game_update(g, in, DT);
    if (saw_event(g, type)) {
      return true;
    }
  }
  return false;
}

static int count_aliens(const Game *g, AlienState state) {
  int n = 0;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      n += g->aliens[r][c].state == state ? 1 : 0;
    }
  }
  return n;
}

static int bunker_cells(const Bunker *b) {
  int n = 0;
  for (int y = 0; y < BUNKER_HEIGHT; y++) {
    for (int x = 0; x < BUNKER_WIDTH; x++) {
      n += b->cells[y][x];
    }
  }
  return n;
}

static void clear_bunkers(Game *g) {
  for (int i = 0; i < BUNKER_COUNT; i++) {
    memset(g->bunkers[i].cells, 0, sizeof(g->bunkers[i].cells));
  }
}

/* A game past the intro with the player safe from alien fire. */
static void start_playing(Game *g, uint32_t seed) {
  game_init(g, seed, 1, DIFFICULTY_NORMAL);
  run(g, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  g->player.invulnerable = 1e6f;
}

static void test_new_game(void) {
  game_init(&game, 1, 1, DIFFICULTY_NORMAL);
  EXPECT_EQ(game.wave, 1);
  EXPECT_EQ(game.phase, PHASE_WAVE_INTRO);
  EXPECT_EQ(game.player.lives, START_LIVES);
  EXPECT_EQ(game.score, 0);
  EXPECT_EQ(game.formation.total, FORMATION_ROWS * FORMATION_COLUMNS);
  EXPECT_EQ(count_aliens(&game, ALIEN_SPAWNING), game.formation.total);
  for (int i = 0; i < BUNKER_COUNT; i++) {
    EXPECT(bunker_cells(&game.bunkers[i]) > BUNKER_WIDTH * BUNKER_HEIGHT / 2);
    EXPECT(game.bunkers[i].x >= 0.0f);
    EXPECT(game.bunkers[i].x + (float)BUNKER_WIDTH <= (float)FIELD_WIDTH);
  }
  /* The formation is centred. */
  float left = game_alien_box(&game, 0, 0).x;
  Box last = game_alien_box(&game, 0, FORMATION_COLUMNS - 1);
  EXPECT(fabsf(left - ((float)FIELD_WIDTH - (last.x + last.w))) < 1.0f);
}

static void test_intro_then_playing(void) {
  game_init(&game, 1, 1, DIFFICULTY_NORMAL);
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  EXPECT_EQ(game.phase, PHASE_PLAYING);
  EXPECT_EQ(count_aliens(&game, ALIEN_ALIVE), game.formation.total);
}

static void test_formation_marches_and_drops(void) {
  start_playing(&game, 2);
  float x0 = game.formation.x;
  float y0 = game.formation.y;
  EXPECT(run_until(&game, IDLE, EVENT_MARCH_STEP, 2.0f));
  EXPECT(game.formation.x > x0);
  EXPECT_EQ(game.formation.y, y0);

  /* Marching right eventually hits the edge, drops and turns. */
  for (int i = 0; i < 400 && game.formation.dir > 0; i++) {
    run_until(&game, IDLE, EVENT_MARCH_STEP, 2.0f);
  }
  EXPECT_EQ(game.formation.dir, -1);
  EXPECT(game.formation.y > y0);
  float left;
  Box b = game_alien_box(&game, 0, FORMATION_COLUMNS - 1);
  left = b.x + b.w;
  EXPECT(left <= (float)FIELD_WIDTH);
}

static void test_shooting_an_alien_scores(void) {
  start_playing(&game, 3);
  clear_bunkers(&game);
  game.formation.fire_timer = 1e6f;
  game.player.x = game_cell_x(&game, 5);
  GameInput fire = {0.0f, true};
  EXPECT(run_until(&game, fire, EVENT_ALIEN_KILLED, 2.0f));
  /* The bottom row of the classic layout is brutes. */
  EXPECT_EQ(game.score, game_alien_points(ALIEN_BRUTE));
  EXPECT_EQ(game.formation.alive, game.formation.total - 1);
  EXPECT_EQ(game.hits, 1);
  EXPECT(game.shots >= 1);
  EXPECT_EQ(game.aliens[FORMATION_ROWS - 1][5].state, ALIEN_DYING);
  run(&game, IDLE, 0.5f);
  EXPECT_EQ(game.aliens[FORMATION_ROWS - 1][5].state, ALIEN_EMPTY);
}

static void test_bullets_erode_bunkers(void) {
  start_playing(&game, 4);
  game.formation.fire_timer = 1e6f;
  Bunker *b = &game.bunkers[1];
  int before = bunker_cells(b);
  unsigned version = b->version;
  game.player.x = b->x + (float)BUNKER_WIDTH / 2.0f;
  GameInput fire = {0.0f, true};
  EXPECT(run_until(&game, fire, EVENT_BUNKER_HIT, 1.0f));
  EXPECT(bunker_cells(b) < before);
  EXPECT(b->version != version);
  EXPECT_EQ(game.score, 0);
}

static void test_player_hit_and_game_over(void) {
  start_playing(&game, 5);
  game.player.invulnerable = 0.0f;
  for (int life = START_LIVES; life > 0; life--) {
    game.player.invulnerable = 0.0f;
    Bullet *b = &game.alien_bullets[0];
    *b = (Bullet){.active = true,
                  .kind = BULLET_PLASMA,
                  .x = game.player.x,
                  .y = (float)PLAYER_Y + 8.0f,
                  .vx = 0.0f,
                  .vy = 10.0f};
    game_update(&game, IDLE, DT);
    EXPECT(saw_event(&game, EVENT_PLAYER_HIT));
    EXPECT_EQ(game.player.lives, life - 1);
    EXPECT(!game_player_flying(&game));
    run(&game, IDLE, 2.0f);
  }
  EXPECT_EQ(game.phase, PHASE_GAME_OVER);
}

static void test_respawn_is_safe(void) {
  start_playing(&game, 6);
  game.player.invulnerable = 0.0f;
  game.player.x = 30.0f;
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = 30.0f,
                                   .y = (float)PLAYER_Y + 8.0f,
                                   .vx = 0.0f,
                                   .vy = 10.0f};
  game_update(&game, IDLE, DT);
  run(&game, IDLE, 2.0f);
  EXPECT(game_player_flying(&game));
  EXPECT(game.player.invulnerable > 0.0f);
  EXPECT_EQ(game.player.x, (float)FIELD_WIDTH / 2.0f);
}

static void test_shield_absorbs_a_hit(void) {
  start_playing(&game, 7);
  game.player.invulnerable = 0.0f;
  game_give_power(&game, POWER_SHIELD);
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = game.player.x,
                                   .y = (float)PLAYER_Y + 8.0f,
                                   .vx = 0.0f,
                                   .vy = 10.0f};
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_SHIELD_HIT));
  EXPECT_EQ(game.player.lives, START_LIVES);
  EXPECT_EQ(game.player.shield, 0.0f);
}

static void test_invasion_ends_the_game(void) {
  start_playing(&game, 8);
  game.formation.y = (float)PLAYER_Y - 4.0f * (float)CELL_HEIGHT;
  EXPECT(run_until(&game, IDLE, EVENT_INVADED, 3.0f));
  run(&game, IDLE, 2.0f);
  EXPECT_EQ(game.phase, PHASE_GAME_OVER);
}

/* A ship won after the formation lands, such as from a shot still in the
   air crossing an extra life score, does not bring the player back. */
static void test_no_respawn_after_invasion(void) {
  start_playing(&game, 8);
  game.formation.y = (float)PLAYER_Y - 4.0f * (float)CELL_HEIGHT;
  EXPECT(run_until(&game, IDLE, EVENT_INVADED, 3.0f));
  game_give_power(&game, POWER_LIFE);
  EXPECT_EQ(game.player.lives, 1);
  run(&game, IDLE, 2.0f);
  EXPECT_EQ(game.phase, PHASE_GAME_OVER);
  EXPECT(!game_player_flying(&game));
}

/* Nor does it if that shot also destroys what landed. */
static void test_no_respawn_after_shooting_the_invaders(void) {
  start_playing(&game, 8);
  game.formation.y = (float)PLAYER_Y - 4.0f * (float)CELL_HEIGHT;
  EXPECT(run_until(&game, IDLE, EVENT_INVADED, 3.0f));
  game_kill_all_aliens(&game);
  game_give_power(&game, POWER_LIFE);
  run(&game, IDLE, 2.0f);
  EXPECT_EQ(game.phase, PHASE_GAME_OVER);
}

static void test_wave_clear_and_next_wave(void) {
  start_playing(&game, 9);
  game_kill_all_aliens(&game);
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_CLEAR, 2.0f));
  EXPECT_EQ(game.phase, PHASE_WAVE_CLEAR);
  int score = game.score;
  EXPECT(score > 0);
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_START, 3.0f));
  EXPECT_EQ(game.wave, 2);
  EXPECT_EQ(game.phase, PHASE_WAVE_INTRO);
  EXPECT(game.formation.y > waves_get(1, DIFFICULTY_NORMAL).start_y);
}

static void test_boss_fight(void) {
  game_init(&game, 10, BOSS_EVERY, DIFFICULTY_NORMAL);
  EXPECT_EQ(game.phase, PHASE_BOSS_WARNING);
  EXPECT(saw_event(&game, EVENT_BOSS_WARNING));
  run(&game, IDLE, game_phase_length(PHASE_BOSS_WARNING) + 0.1f);
  EXPECT(game.boss.active);
  EXPECT_EQ(game.boss.hp, waves_get(BOSS_EVERY, DIFFICULTY_NORMAL).boss_hp);

  /* The boss weaves smoothly, even as it gets hurt. */
  game.player.invulnerable = 1e6f;
  float x_before = game.boss.x;
  game.boss.hp -= 10;
  game_update(&game, IDLE, DT);
  EXPECT(fabsf(game.boss.x - x_before) < 2.0f);
  game.boss.hp += 10;

  /* Once it has flown in, it is where game_boss_x_ahead says it will be,
     bobbing and all. */
  run(&game, IDLE, 3.5f);
  EXPECT(game.boss.arrived);
  float predicted = game_boss_x_ahead(&game, 5.0f);
  for (int i = 0; i < frames(5.0f); i++) {
    game.player.invulnerable = 1e6f;
    game_update(&game, IDLE, DT);
  }
  EXPECT(fabsf(game.boss.x - predicted) < 2.0f);

  /* Shoot it down from wherever it is. */
  game.player.invulnerable = 1e6f;
  clear_bunkers(&game);
  bool killed = false;
  for (int i = 0; i < 60 * 120 && !killed; i++) {
    game.player.x = game.boss.x;
    game.player.invulnerable = 1e6f;
    game_update(&game, (GameInput){0.0f, true}, DT);
    killed = saw_event(&game, EVENT_BOSS_KILLED);
  }
  EXPECT(killed);
  /* Out of the way of the extra life it drops. */
  game.player.x = 20.0f;
  EXPECT_EQ(game.bosses_beaten, 1);
  EXPECT(game.score >=
         1000 + BOSS_HIT_POINTS *
                    waves_get(BOSS_EVERY, DIFFICULTY_NORMAL).boss_hp);
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_CLEAR, 3.0f));

  /* Its extra life is still falling into the next wave. */
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_START, 3.0f));
  bool life = false;
  for (int i = 0; i < POWERUPS_MAX; i++) {
    life = life ||
           (game.powerups[i].active && game.powerups[i].kind == POWER_LIFE);
  }
  EXPECT(life);
}

static void test_powerups(void) {
  start_playing(&game, 11);
  clear_bunkers(&game);
  game.formation.fire_timer = 1e6f;
  game.powerups[0] = (Powerup){true, POWER_SPREAD, game.player.x,
                               (float)PLAYER_Y + 8.0f, 0.0f};
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_POWERUP_TAKEN));
  EXPECT(game.player.spread > 0.0f);

  game_update(&game, (GameInput){0.0f, true}, DT);
  int active = 0;
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    active += game.player_bullets[i].active ? 1 : 0;
  }
  EXPECT_EQ(active, 3);

  run(&game, IDLE, game_power_duration(POWER_SPREAD) + 0.1f);
  EXPECT_EQ(game.player.spread, 0.0f);

  int lives = game.player.lives;
  game_give_power(&game, POWER_LIFE);
  EXPECT_EQ(game.player.lives, lives + 1);
}

static void test_extra_life_from_score(void) {
  start_playing(&game, 12);
  game.score = EXTRA_LIFE_EVERY - 10;
  game.formation.fire_timer = 1e6f;
  clear_bunkers(&game);
  game.player.x = game_cell_x(&game, 0);
  EXPECT(run_until(&game, (GameInput){0.0f, true}, EVENT_ALIEN_KILLED, 2.0f));
  EXPECT_EQ(game.player.lives, START_LIVES + 1);
  EXPECT_EQ(game.next_life_score, 2 * EXTRA_LIFE_EVERY);
}

static void test_bullets_clash(void) {
  start_playing(&game, 13);
  clear_bunkers(&game);
  game.formation.fire_timer = 1e6f;
  game.player_bullets[0] = (Bullet){.active = true,
                                    .kind = BULLET_PLAYER,
                                    .x = 100.0f,
                                    .y = 150.0f,
                                    .vx = 0.0f,
                                    .vy = -300.0f};
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = 100.0f,
                                   .y = 140.0f,
                                   .vx = 0.0f,
                                   .vy = 100.0f};
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_BULLETS_CLASH));
  EXPECT(!game.player_bullets[0].active);
  EXPECT(!game.alien_bullets[0].active);
}

/* Rapid spread fire allows more bullets than the pool holds. Every shot
   the game reports must be a whole volley of real bullets. */
static void test_full_bullet_pool_holds_fire(void) {
  start_playing(&game, 15);
  clear_bunkers(&game);
  game.formation.fire_timer = 1e6f;
  game.player.invulnerable = 1e6f;
  for (int i = 0; i < frames(2.0f); i++) {
    game_give_power(&game, POWER_RAPID);
    game_give_power(&game, POWER_SPREAD);
    game.player.x = 330.0f;
    int shots_before = game.shots;
    game_update(&game, (GameInput){0.0f, true}, DT);
    int fired = game.shots - shots_before;
    EXPECT(fired == 0 || fired == 3);
    EXPECT_EQ(saw_event(&game, EVENT_PLAYER_SHOOT), fired > 0);
  }
}

static void test_player_stays_on_field(void) {
  start_playing(&game, 14);
  run(&game, (GameInput){-1.0f, false}, 5.0f);
  EXPECT(game.player.x >= 0.0f);
  run(&game, (GameInput){1.0f, false}, 5.0f);
  EXPECT(game.player.x <= (float)FIELD_WIDTH);
}

static void test_difficulty_sets_lives_and_waves(void) {
  static Game easy;
  static Game hard;
  game_init(&easy, 5, 1, DIFFICULTY_EASY);
  game_init(&hard, 5, 1, DIFFICULTY_HARD);
  EXPECT_EQ(easy.player.lives, START_LIVES + 1);
  EXPECT_EQ(hard.player.lives, START_LIVES - 1);
  EXPECT(easy.info.fire_interval > hard.info.fire_interval);
  EXPECT_EQ(hard.difficulty, DIFFICULTY_HARD);

  /* Out of range falls back to normal. */
  game_init(&easy, 5, 1, DIFFICULTY_COUNT);
  EXPECT_EQ(easy.difficulty, DIFFICULTY_NORMAL);
  EXPECT_EQ(easy.player.lives, START_LIVES);
}

static void test_mothership_kills_are_counted(void) {
  start_playing(&game, 16);
  clear_bunkers(&game);
  game.formation.fire_timer = 1e6f;
  game.ufo = (Ufo){.active = true, .x = 100.0f, .dir = 1.0f};
  game.player_bullets[0] = (Bullet){.active = true,
                                    .kind = BULLET_PLAYER,
                                    .x = 100.0f,
                                    .y = (float)UFO_Y + 4.0f,
                                    .vx = 0.0f,
                                    .vy = -10.0f};
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_UFO_KILLED));
  EXPECT_EQ(game.ufos_downed, 1);
}

/* A mothership shot as it flies in drops its power-up where the ship can
   get to it. */
static void test_powerups_fall_within_reach(void) {
  for (int side = 0; side < 2; side++) {
    start_playing(&game, 17);
    clear_bunkers(&game);
    game.formation.fire_timer = 1e6f;
    float x = side == 0 ? -14.0f : (float)FIELD_WIDTH + 14.0f;
    game.ufo = (Ufo){.active = true, .x = x, .dir = 1.0f};
    game.player_bullets[0] =
        (Bullet){.active = true,
                 .kind = BULLET_PLAYER,
                 .x = side == 0 ? 4.0f : (float)FIELD_WIDTH - 4.0f,
                 .y = (float)UFO_Y + 4.0f,
                 .vy = -10.0f};
    game_update(&game, IDLE, DT);
    EXPECT(saw_event(&game, EVENT_UFO_KILLED));
    GameInput towards = {side == 0 ? -1.0f : 1.0f, false};
    EXPECT(run_until(&game, towards, EVENT_POWERUP_TAKEN, 6.0f));
  }
}

static void test_same_seed_same_game(void) {
  static Game a;
  static Game b;
  game_init(&a, 77, 1, DIFFICULTY_NORMAL);
  game_init(&b, 77, 1, DIFFICULTY_NORMAL);
  for (int i = 0; i < 60 * 30; i++) {
    GameInput in = {sinf((float)i * 0.05f), i % 20 < 10};
    game_update(&a, in, DT);
    game_update(&b, in, DT);
  }
  EXPECT_EQ(a.score, b.score);
  EXPECT_EQ(a.player.lives, b.player.lives);
  EXPECT_EQ(a.formation.alive, b.formation.alive);
  EXPECT(a.shots > 0);
}

/* Puts a player bullet just under the alien at r, c, about to hit it. */
static void shoot_at(Game *g, int r, int c, int volley) {
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    if (!g->player_bullets[i].active) {
      g->player_bullets[i] = (Bullet){.active = true,
                                      .kind = BULLET_PLAYER,
                                      .x = game_alien_x(g, r, c),
                                      .y = game_alien_y(g, r, c) + 4.0f,
                                      .vy = -10.0f,
                                      .volley = volley};
      return;
    }
  }
}

/* Puts a player bullet at the top of the screen, about to miss. */
static void miss(Game *g, float x, int volley) {
  for (int i = 0; i < PLAYER_BULLETS_MAX; i++) {
    if (!g->player_bullets[i].active) {
      g->player_bullets[i] = (Bullet){.active = true,
                                      .kind = BULLET_PLAYER,
                                      .x = x,
                                      .y = -7.9f,
                                      .vy = -300.0f,
                                      .volley = volley};
      return;
    }
  }
}

/* A quiet game: no alien fire, no dives, no bunkers in the way. */
static void start_quiet(Game *g, uint32_t seed, int wave) {
  game_init(g, seed, wave, DIFFICULTY_NORMAL);
  run(g, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  g->player.invulnerable = 1e6f;
  g->formation.fire_timer = 1e6f;
  g->formation.dive_timer = 1e6f;
  g->formation.step_timer = 1e6f;
  clear_bunkers(g);
}

static void test_combo_multiplies_score(void) {
  start_quiet(&game, 20, 1);
  EXPECT_EQ(game_multiplier(&game), 1);
  /* The top row of the classic layout is darts. */
  for (int c = 0; c < COMBO_STEP; c++) {
    shoot_at(&game, 0, c, 100 + c);
    game_update(&game, IDLE, DT);
  }
  EXPECT_EQ(game.combo, COMBO_STEP);
  EXPECT_EQ(game_multiplier(&game), 2);
  EXPECT(saw_event(&game, EVENT_COMBO_UP));

  int score = game.score;
  shoot_at(&game, 1, 0, 200);
  game_update(&game, IDLE, DT);
  EXPECT_EQ(game.score - score, 2 * game_alien_points(ALIEN_CRAB));
  EXPECT(saw_event(&game, EVENT_POINTS));

  /* A miss breaks it. */
  miss(&game, 50.0f, 300);
  game_update(&game, IDLE, DT);
  EXPECT_EQ(game.combo, 0);
  EXPECT(saw_event(&game, EVENT_COMBO_LOST));
  EXPECT_EQ(game.best_combo, COMBO_STEP + 1);
}

static void test_combo_caps(void) {
  start_quiet(&game, 21, 1);
  game.combo = COMBO_STEP * (MULTIPLIER_MAX + 3);
  EXPECT_EQ(game_multiplier(&game), MULTIPLIER_MAX);
}

/* The side shots of a spread volley that hits do not break the combo. */
static void test_spread_volley_keeps_combo(void) {
  start_quiet(&game, 22, 1);
  game.combo = 5;
  shoot_at(&game, 0, 3, 7);
  miss(&game, 20.0f, 7);
  miss(&game, 360.0f, 7);
  game_update(&game, IDLE, DT);
  run(&game, IDLE, 0.1f);
  EXPECT_EQ(game.combo, 6);

  /* A volley that hits nothing does. */
  miss(&game, 20.0f, 8);
  miss(&game, 360.0f, 8);
  run(&game, IDLE, 0.1f);
  EXPECT_EQ(game.combo, 0);
}

/* Shots fired with nothing to hit, while a wave warps in or a boss arrives
   or goes up, cost neither the combo nor accuracy. */
static void test_warm_up_shots_do_not_count(void) {
  GameInput fire = {0.0f, true};
  for (int wave = 1; wave <= BOSS_EVERY; wave += BOSS_EVERY - 1) {
    game_init(&game, 24, wave, DIFFICULTY_NORMAL);
    clear_bunkers(&game);
    game.player.x = 12.0f;
    game.combo = COMBO_STEP;
    run(&game, fire, game_phase_length(game.phase) - 0.1f);
    EXPECT(game.volleys > 0);
    EXPECT_EQ(game.shots, 0);
    EXPECT_EQ(game.combo, COMBO_STEP);
    run(&game, IDLE, 1.0f);
    EXPECT_EQ(game.combo, COMBO_STEP);
  }

  /* The shots in the air as a boss is beaten. */
  run(&game, IDLE, 4.0f);
  EXPECT(game.boss.arrived);
  game.player.invulnerable = 1e6f;
  game.boss.dying = 0.001f;
  miss(&game, 20.0f, 1000);
  game_update(&game, IDLE, DT);
  EXPECT_EQ(game.combo, COMBO_STEP);

  /* One that does hit counts as a shot and a hit. */
  start_quiet(&game, 24, 1);
  shoot_at(&game, 0, 0, 1000);
  game.player_bullets[0].warm_up = true;
  game_update(&game, IDLE, DT);
  EXPECT_EQ(game.hits, 1);
  EXPECT_EQ(game.shots, 1);
  EXPECT_EQ(game.combo, 1);
}

static void test_losing_a_ship_breaks_combo(void) {
  start_quiet(&game, 23, 1);
  game.combo = 20;
  game.player.invulnerable = 0.0f;
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = game.player.x,
                                   .y = (float)PLAYER_Y + 8.0f,
                                   .vy = 10.0f};
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_PLAYER_HIT));
  EXPECT_EQ(game.combo, 0);
}

static void test_graze_scores(void) {
  start_quiet(&game, 24, 1);
  game.player.invulnerable = 0.0f;
  game.player.x = 200.0f;
  /* Falls just past the right wing. */
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = 200.0f + 12.0f,
                                   .y = (float)PLAYER_Y - 20.0f,
                                   .vy = 120.0f};
  int score = game.score;
  EXPECT(run_until(&game, IDLE, EVENT_GRAZE, 1.0f));
  EXPECT_EQ(game.grazes, 1);
  EXPECT_EQ(game.score - score, GRAZE_POINTS);
  EXPECT_EQ(game.player.lives, START_LIVES);
  /* Once only. */
  run(&game, IDLE, 0.5f);
  EXPECT_EQ(game.grazes, 1);
}

static void test_no_graze_when_hit(void) {
  start_quiet(&game, 25, 1);
  game.player.invulnerable = 0.0f;
  game.alien_bullets[0] = (Bullet){.active = true,
                                   .kind = BULLET_PLASMA,
                                   .x = game.player.x,
                                   .y = (float)PLAYER_Y - 20.0f,
                                   .vy = 120.0f};
  EXPECT(run_until(&game, IDLE, EVENT_PLAYER_HIT, 1.0f));
  run(&game, IDLE, 0.5f);
  EXPECT_EQ(game.grazes, 0);
}

/* A hit on the shield is not a graze of the bullets beside the one that
   hit. */
static void test_no_graze_from_a_shield_hit(void) {
  start_quiet(&game, 25, 1);
  game.player.invulnerable = 0.0f;
  game_give_power(&game, POWER_SHIELD);
  for (int i = 0; i < 2; i++) {
    game.alien_bullets[i] = (Bullet){.active = true,
                                     .kind = BULLET_PLASMA,
                                     .x = game.player.x + 12.0f * (float)i,
                                     .y = (float)PLAYER_Y - 10.0f,
                                     .vy = 120.0f};
  }
  EXPECT(run_until(&game, IDLE, EVENT_SHIELD_HIT, 1.0f));
  run(&game, IDLE, 1.0f);
  EXPECT_EQ(game.grazes, 0);
}

static void test_point_blank_doubles(void) {
  start_quiet(&game, 26, 1);
  /* Bring the formation down so its bottom row is past the line. */
  game.formation.y = (float)POINT_BLANK_Y + 4.0f -
                     ((float)FORMATION_ROWS - 0.5f) * (float)CELL_HEIGHT;
  int score = game.score;
  shoot_at(&game, FORMATION_ROWS - 1, 4, 1);
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_POINT_BLANK));
  EXPECT_EQ(game.score - score, 2 * game_alien_points(ALIEN_BRUTE));
}

static void test_armoured_brutes(void) {
  EXPECT_EQ(waves_get(1, DIFFICULTY_NORMAL).brute_hp, 1);
  start_quiet(&game, 27, 3);
  /* Only the front row wears armour. */
  int r = FORMATION_ROWS - 1;
  int c = -1;
  for (int j = 0; j < FORMATION_COLUMNS && c < 0; j++) {
    if (game.aliens[r][j].state == ALIEN_ALIVE &&
        game.aliens[r][j].kind == ALIEN_BRUTE) {
      c = j;
    }
  }
  EXPECT(c >= 0);
  for (int i = 0; i < r; i++) {
    for (int j = 0; j < FORMATION_COLUMNS; j++) {
      if (game.aliens[i][j].kind == ALIEN_BRUTE &&
          game.aliens[i][j].state == ALIEN_ALIVE) {
        EXPECT_EQ(game.aliens[i][j].hp, 1);
      }
    }
  }
  EXPECT_EQ(game.aliens[r][c].hp, 2);
  int score = game.score;
  shoot_at(&game, r, c, 1);
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_ALIEN_HURT));
  EXPECT_EQ(game.aliens[r][c].state, ALIEN_ALIVE);
  EXPECT_EQ(game.score, score);
  EXPECT_EQ(game.combo, 1);
  shoot_at(&game, r, c, 2);
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_ALIEN_KILLED));
}

static int find_diver(const Game *g) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state == ALIEN_DIVING) {
        return r * FORMATION_COLUMNS + c;
      }
    }
  }
  return -1;
}

static void test_no_dives_on_wave_one(void) {
  start_playing(&game, 28);
  game.formation.fire_timer = 1e6f;
  for (int i = 0; i < frames(20.0f); i++) {
    game_update(&game, IDLE, DT);
    EXPECT(!saw_event(&game, EVENT_ALIEN_DIVE));
  }
}

static void test_aliens_dive_and_return(void) {
  game_init(&game, 29, 2, DIFFICULTY_NORMAL);
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  game.player.invulnerable = 1e6f;
  game.formation.fire_timer = 1e6f;
  game.player.x = 20.0f;
  EXPECT(run_until(&game, IDLE, EVENT_ALIEN_DIVE, 20.0f));
  int d = find_diver(&game);
  EXPECT(d >= 0);
  int r = d / FORMATION_COLUMNS;
  int c = d % FORMATION_COLUMNS;
  EXPECT(game.aliens[r][c].kind != ALIEN_BRUTE);
  EXPECT_EQ(game.formation.alive, game.formation.total);

  /* It goes off the bottom and comes back to its place. */
  bool below = false;
  for (int i = 0; i < frames(15.0f); i++) {
    game_update(&game, IDLE, DT);
    if (game.aliens[r][c].state != ALIEN_DIVING) {
      break;
    }
    below = below || game.aliens[r][c].stage == DIVE_RETURN;
  }
  EXPECT(below);
  EXPECT_EQ(game.aliens[r][c].state, ALIEN_ALIVE);
}

/* Leaves only the aliens in the top corners, the right one coming back from
   a dive, and the formation marching right. */
static Alien *only_a_returning_diver(Game *g, uint32_t seed) {
  start_quiet(g, seed, 1);
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (r > 0 || (c > 0 && c < FORMATION_COLUMNS - 1)) {
        g->aliens[r][c].state = ALIEN_EMPTY;
      }
    }
  }
  g->formation.alive = 2;
  g->formation.step_timer = 0.0f;
  Alien *a = &g->aliens[0][FORMATION_COLUMNS - 1];
  a->state = ALIEN_DIVING;
  a->stage = DIVE_RETURN;
  a->x = game_cell_x(g, FORMATION_COLUMNS - 1);
  a->y = -12.0f;
  return a;
}

/* The formation turns before the place of an alien out diving leaves the
   screen, rather than stranding it there when it comes back. */
static void test_formation_keeps_room_for_divers(void) {
  Alien *a = only_a_returning_diver(&game, 40);
  a->stage = DIVE_ATTACK;
  a->shots = 1;
  float y = game.formation.y;
  for (int i = 0; i < frames(3.0f); i++) {
    /* Held in its dive. */
    a->y = 100.0f;
    a->vy = 0.0f;
    game_update(&game, IDLE, DT);
    EXPECT(game_cell_x(&game, 0) > 0.0f);
    EXPECT(game_cell_x(&game, FORMATION_COLUMNS - 1) < (float)FIELD_WIDTH);
  }
  EXPECT(game.formation.y > y);
}

/* A formation that is past an edge drops once, then marches back. */
static void test_formation_drops_once_at_an_edge(void) {
  start_quiet(&game, 41, 1);
  game.formation.x = (float)FIELD_WIDTH - 10.5f * (float)CELL_WIDTH;
  float y = game.formation.y;
  int steps = game.formation.steps;
  while (game.formation.steps < steps + 5) {
    game.formation.step_timer = 0.0f;
    game_update(&game, IDLE, 1.0f / 120.0f);
  }
  EXPECT_EQ(game.formation.dir, -1);
  EXPECT(game.formation.y - y < 10.0f);
}

/* A diver finds its place again however fast the formation marches. */
static void test_diver_catches_a_fast_formation(void) {
  Alien *a = only_a_returning_diver(&game, 42);
  run(&game, IDLE, 2.0f);
  EXPECT_EQ(a->state, ALIEN_ALIVE);
}

/* An alien by the side of the screen loops inwards, not off it. */
static void test_dive_loop_stays_on_screen(void) {
  for (int side = 0; side < 2; side++) {
    int c = side == 0 ? 0 : FORMATION_COLUMNS - 1;
    start_quiet(&game, 43, 2);
    game.formation.x =
        side == 0
            ? 2.0f
            : (float)(FIELD_WIDTH - FORMATION_COLUMNS * CELL_WIDTH) - 2.0f;
    Alien *a = &game.aliens[0][c];
    a->state = ALIEN_DIVING;
    a->stage = DIVE_LOOP;
    a->dive_time = 0.0f;
    a->start_x = game_cell_x(&game, c);
    a->start_y = game_cell_y(&game, 0);
    a->x = a->start_x;
    a->y = a->start_y;
    for (int i = 0; i < frames(1.0f); i++) {
      float x = a->x;
      game_update(&game, IDLE, DT);
      EXPECT(a->x >= 8.0f && a->x <= (float)FIELD_WIDTH - 8.0f);
      EXPECT(fabsf(a->x - x) < 4.0f);
    }
  }
}

static void test_shooting_a_diver_doubles(void) {
  game_init(&game, 30, 2, DIFFICULTY_NORMAL);
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  game.player.invulnerable = 1e6f;
  game.formation.fire_timer = 1e6f;
  EXPECT(run_until(&game, IDLE, EVENT_ALIEN_DIVE, 20.0f));
  run(&game, IDLE, 0.3f);
  int d = find_diver(&game);
  EXPECT(d >= 0);
  int r = d / FORMATION_COLUMNS;
  int c = d % FORMATION_COLUMNS;
  int score = game.score;
  shoot_at(&game, r, c, 1);
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_ALIEN_KILLED));
  EXPECT_EQ(game.score - score, 2 * game_alien_points(game.aliens[r][c].kind));
}

static void test_diver_crashes_into_ship(void) {
  game_init(&game, 31, 2, DIFFICULTY_NORMAL);
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  game.player.invulnerable = 1e6f;
  game.formation.fire_timer = 1e6f;
  EXPECT(run_until(&game, IDLE, EVENT_ALIEN_DIVE, 20.0f));
  int d = find_diver(&game);
  int r = d / FORMATION_COLUMNS;
  int c = d % FORMATION_COLUMNS;
  Alien *a = &game.aliens[r][c];
  a->stage = DIVE_ATTACK;
  a->shots = 1;
  a->x = game.player.x;
  a->y = (float)PLAYER_Y + 4.0f;
  a->vy = 100.0f;
  game.player.invulnerable = 0.0f;
  int score = game.score;
  game_update(&game, IDLE, DT);
  EXPECT(saw_event(&game, EVENT_PLAYER_HIT));
  EXPECT_EQ(a->state, ALIEN_DYING);
  EXPECT_EQ(game.score, score);
  EXPECT_EQ(game.player.lives, START_LIVES - 1);
}

static void test_dreadnought_fight(void) {
  int wave = 2 * BOSS_EVERY;
  game_init(&game, 31, wave, DIFFICULTY_NORMAL);
  EXPECT_EQ(game.phase, PHASE_BOSS_WARNING);
  EXPECT_EQ(game.events[0].value, (int)BOSS_DREADNOUGHT);
  run(&game, IDLE, game_phase_length(PHASE_BOSS_WARNING) + 0.1f);
  EXPECT(game.boss.active);
  EXPECT_EQ(game.boss.kind, BOSS_DREADNOUGHT);
  EXPECT(game_boss_box(&game).w > 60.0f);

  /* Flies in, then sweeps from side to side within the field, where
     game_boss_x_ahead says it will be. */
  game.player.invulnerable = 1e6f;
  run(&game, IDLE, 4.0f);
  float predicted = game_boss_x_ahead(&game, 6.0f);
  float lo = 1e9f;
  float hi = -1e9f;
  for (int i = 0; i < frames(6.0f); i++) {
    game.player.invulnerable = 1e6f;
    game_update(&game, IDLE, DT);
    lo = fminf(lo, game.boss.x);
    hi = fmaxf(hi, game.boss.x);
  }
  EXPECT(fabsf(game.boss.x - predicted) < 2.0f);
  EXPECT(hi - lo > 100.0f);
  Box box = game_boss_box(&game);
  EXPECT(box.x >= 0.0f && box.x + box.w <= (float)FIELD_WIDTH);

  /* Its curtains leave one gap. */
  memset(game.alien_bullets, 0, sizeof(game.alien_bullets));
  game.boss.fan_timer = DT / 2.0f;
  game.boss.burst_timer = 1e6f;
  game_update(&game, IDLE, DT);
  int curtain = 0;
  for (int i = 0; i < ALIEN_BULLETS_MAX; i++) {
    curtain += game.alien_bullets[i].active ? 1 : 0;
  }
  EXPECT(curtain >= 10 && curtain <= 14);

  /* It can be beaten. */
  clear_bunkers(&game);
  bool killed = false;
  for (int i = 0; i < 60 * 120 && !killed; i++) {
    game.player.x = game_boss_x_ahead(&game, 0.4f);
    game.player.invulnerable = 1e6f;
    game_update(&game, (GameInput){0.0f, true}, DT);
    killed = saw_event(&game, EVENT_BOSS_KILLED);
  }
  EXPECT(killed);
  EXPECT_EQ(game.bosses_beaten, 1);
}

static void test_armoured_darts_from_wave_21(void) {
  start_quiet(&game, 32, 21);
  int armoured = 0;
  for (int c = 0; c < FORMATION_COLUMNS; c++) {
    const Alien *a = &game.aliens[0][c];
    if (a->state == ALIEN_ALIVE && a->kind == ALIEN_DART) {
      EXPECT_EQ(a->hp, 2);
      EXPECT_EQ(a->hp_max, 2);
      armoured++;
    }
  }
  EXPECT(armoured > 0);
  /* Not before. */
  start_quiet(&game, 32, 19);
  for (int c = 0; c < FORMATION_COLUMNS; c++) {
    if (game.aliens[0][c].state == ALIEN_ALIVE &&
        game.aliens[0][c].kind == ALIEN_DART) {
      EXPECT_EQ(game.aliens[0][c].hp, 1);
    }
  }
}

static void test_brutes_dive_from_wave_11(void) {
  game_init(&game, 33, 11, DIFFICULTY_NORMAL);
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  /* Leave only brutes. */
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      Alien *a = &game.aliens[r][c];
      if (a->state == ALIEN_ALIVE && a->kind != ALIEN_BRUTE) {
        a->state = ALIEN_EMPTY;
        game.formation.alive--;
      }
    }
  }
  EXPECT(game.formation.alive > 1);
  game.player.invulnerable = 1e6f;
  game.formation.fire_timer = 1e6f;
  game.formation.step_timer = 1e6f;
  EXPECT(run_until(&game, IDLE, EVENT_ALIEN_DIVE, 30.0f));
  int d = find_diver(&game);
  EXPECT(d >= 0);
  EXPECT_EQ(game.aliens[d / FORMATION_COLUMNS][d % FORMATION_COLUMNS].kind,
            ALIEN_BRUTE);
}

static void test_divers_fire_twice_from_wave_21(void) {
  for (int pass = 0; pass < 2; pass++) {
    int wave = pass == 0 ? 19 : 21;
    game_init(&game, 34, wave, DIFFICULTY_NORMAL);
    run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
    game.player.invulnerable = 1e6f;
    game.formation.fire_timer = 1e6f;
    game.formation.step_timer = 1e6f;
    game.info.divers_max = 1;
    game.player.x = 20.0f;
    EXPECT(run_until(&game, IDLE, EVENT_ALIEN_DIVE, 30.0f));
    int d = find_diver(&game);
    int r = d / FORMATION_COLUMNS;
    int c = d % FORMATION_COLUMNS;
    while (game.aliens[r][c].state == ALIEN_DIVING &&
           game.aliens[r][c].stage != DIVE_RETURN) {
      game.player.invulnerable = 1e6f;
      game.player.x = 20.0f;
      game_update(&game, IDLE, DT);
    }
    EXPECT_EQ(game.aliens[r][c].shots, pass == 0 ? 1 : 2);
  }
}

static void test_last_alien_is_announced(void) {
  start_quiet(&game, 32, 1);
  bool announced = false;
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (r == 0 && c == 0) {
        continue;
      }
      shoot_at(&game, r, c, r * 100 + c);
      game_update(&game, IDLE, DT);
      if (saw_event(&game, EVENT_LAST_ALIEN)) {
        EXPECT(!announced);
        announced = true;
        EXPECT_EQ(game.events[game.event_count - 1].value, 0);
      }
    }
  }
  EXPECT(announced);
  EXPECT_EQ(game.formation.alive, 1);
}

static void test_wave_grades(void) {
  start_quiet(&game, 33, 1);
  /* A quick, flawless, perfectly accurate clear. */
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      shoot_at(&game, r, c, r * 100 + c);
      game.shots++;
      game.wave_shots++;
      game_update(&game, IDLE, DT);
    }
  }
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_CLEAR, 2.0f));
  WaveResult res = game.result;
  EXPECT_EQ(res.clear, 100);
  EXPECT_EQ(res.no_damage, 100);
  EXPECT(res.speed > 0);
  EXPECT_EQ(res.accuracy, 100);
  EXPECT_EQ(res.total, res.clear + res.no_damage + res.speed + res.accuracy);

  /* Losing a ship costs the no damage bonus; a slow clear the speed. */
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_START, 3.0f));
  run(&game, IDLE, game_phase_length(PHASE_WAVE_INTRO) + 0.1f);
  game.formation.fire_timer = 1e6f;
  game.formation.dive_timer = 1e6f;
  game.formation.step_timer = 1e6f;
  game.wave_ships_lost = 1;
  game.phase_time = 100.0f;
  game_kill_all_aliens(&game);
  EXPECT(run_until(&game, IDLE, EVENT_WAVE_CLEAR, 2.0f));
  EXPECT_EQ(game.result.clear, 200);
  EXPECT_EQ(game.result.no_damage, 0);
  EXPECT_EQ(game.result.speed, 0);
  EXPECT_EQ(game.result.accuracy, 0);
}

int main(void) {
  RUN_TEST(test_new_game);
  RUN_TEST(test_intro_then_playing);
  RUN_TEST(test_formation_marches_and_drops);
  RUN_TEST(test_shooting_an_alien_scores);
  RUN_TEST(test_bullets_erode_bunkers);
  RUN_TEST(test_player_hit_and_game_over);
  RUN_TEST(test_respawn_is_safe);
  RUN_TEST(test_shield_absorbs_a_hit);
  RUN_TEST(test_invasion_ends_the_game);
  RUN_TEST(test_no_respawn_after_invasion);
  RUN_TEST(test_no_respawn_after_shooting_the_invaders);
  RUN_TEST(test_wave_clear_and_next_wave);
  RUN_TEST(test_boss_fight);
  RUN_TEST(test_dreadnought_fight);
  RUN_TEST(test_armoured_darts_from_wave_21);
  RUN_TEST(test_brutes_dive_from_wave_11);
  RUN_TEST(test_divers_fire_twice_from_wave_21);
  RUN_TEST(test_powerups);
  RUN_TEST(test_extra_life_from_score);
  RUN_TEST(test_bullets_clash);
  RUN_TEST(test_full_bullet_pool_holds_fire);
  RUN_TEST(test_player_stays_on_field);
  RUN_TEST(test_difficulty_sets_lives_and_waves);
  RUN_TEST(test_mothership_kills_are_counted);
  RUN_TEST(test_powerups_fall_within_reach);
  RUN_TEST(test_same_seed_same_game);
  RUN_TEST(test_combo_multiplies_score);
  RUN_TEST(test_combo_caps);
  RUN_TEST(test_spread_volley_keeps_combo);
  RUN_TEST(test_warm_up_shots_do_not_count);
  RUN_TEST(test_losing_a_ship_breaks_combo);
  RUN_TEST(test_graze_scores);
  RUN_TEST(test_no_graze_when_hit);
  RUN_TEST(test_no_graze_from_a_shield_hit);
  RUN_TEST(test_point_blank_doubles);
  RUN_TEST(test_armoured_brutes);
  RUN_TEST(test_no_dives_on_wave_one);
  RUN_TEST(test_aliens_dive_and_return);
  RUN_TEST(test_formation_keeps_room_for_divers);
  RUN_TEST(test_formation_drops_once_at_an_edge);
  RUN_TEST(test_diver_catches_a_fast_formation);
  RUN_TEST(test_dive_loop_stays_on_screen);
  RUN_TEST(test_shooting_a_diver_doubles);
  RUN_TEST(test_diver_crashes_into_ship);
  RUN_TEST(test_last_alien_is_announced);
  RUN_TEST(test_wave_grades);
  return TEST_REPORT();
}
