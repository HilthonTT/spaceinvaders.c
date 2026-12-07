#include "game_internal.h"

#include <math.h>

/* Bunkers: arches of solid pixels that shots and marching aliens wear
   away. */

void bunkers_build(Game *g) {
  float gap = (float)FIELD_WIDTH / (float)BUNKER_COUNT;
  for (int i = 0; i < BUNKER_COUNT; i++) {
    Bunker *b = &g->bunkers[i];
    b->x = floorf(gap * ((float)i + 0.5f) - (float)BUNKER_WIDTH / 2);
    b->y = (float)BUNKER_Y;
    b->version++;
    for (int y = 0; y < BUNKER_HEIGHT; y++) {
      for (int x = 0; x < BUNKER_WIDTH; x++) {
        /* An arch: rounded top corners and a notch underneath. */
        int dx = x < BUNKER_WIDTH / 2 ? x : BUNKER_WIDTH - 1 - x;
        bool corner = y + dx < 5;
        bool notch = y >= BUNKER_HEIGHT - 7 && dx >= 9 &&
                     (y - (BUNKER_HEIGHT - 7)) + (BUNKER_WIDTH / 2 - dx) >= 3;
        b->cells[y][x] = corner || notch ? 0 : 1;
      }
    }
  }
}

/* Clears a ragged circle of cells around (cx, cy), in bunker cells. */
static void carve(Game *g, Bunker *b, int cx, int cy, int radius) {
  for (int y = cy - radius; y <= cy + radius; y++) {
    for (int x = cx - radius; x <= cx + radius; x++) {
      if (x < 0 || y < 0 || x >= BUNKER_WIDTH || y >= BUNKER_HEIGHT) {
        continue;
      }
      int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
      bool edge = d2 > (radius - 1) * (radius - 1);
      if (d2 <= radius * radius && (!edge || rng_int(&g->rng, 2) == 0)) {
        b->cells[y][x] = 0;
      }
    }
  }
  b->version++;
}

/* If box touches solid cells, carves them and returns true. Bullets going
   down carve from their lowest solid cell, going up from their highest. */
bool bunkers_hit(Game *g, Box box, bool downward, int radius) {
  for (int i = 0; i < BUNKER_COUNT; i++) {
    Bunker *b = &g->bunkers[i];
    Box area = {b->x, b->y, (float)BUNKER_WIDTH, (float)BUNKER_HEIGHT};
    if (!box_overlap(box, area)) {
      continue;
    }

    int x0 = (int)floorf(box.x - b->x);
    int x1 = (int)ceilf(box.x + box.w - b->x);
    int y0 = (int)floorf(box.y - b->y);
    int y1 = (int)ceilf(box.y + box.h - b->y);
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > BUNKER_WIDTH ? BUNKER_WIDTH : x1;
    y1 = y1 > BUNKER_HEIGHT ? BUNKER_HEIGHT : y1;

    for (int k = 0; k < y1 - y0; k++) {
      int y = downward ? y0 + k : y1 - 1 - k;
      for (int x = x0; x < x1; x++) {
        if (b->cells[y][x]) {
          carve(g, b, x, downward ? y + 1 : y - 1, radius);
          game_emit(g, EVENT_BUNKER_HIT, b->x + (float)x, b->y + (float)y, 0);
          return true;
        }
      }
    }
  }
  return false;
}

/* Aliens that march into a bunker eat through it. */
void bunkers_erode(Game *g) {
  for (int r = 0; r < FORMATION_ROWS; r++) {
    for (int c = 0; c < FORMATION_COLUMNS; c++) {
      if (g->aliens[r][c].state != ALIEN_ALIVE) {
        continue;
      }
      Box a = game_alien_box(g, r, c);
      for (int i = 0; i < BUNKER_COUNT; i++) {
        Bunker *b = &g->bunkers[i];
        Box area = {b->x, b->y, (float)BUNKER_WIDTH, (float)BUNKER_HEIGHT};
        if (!box_overlap(a, area)) {
          continue;
        }
        bool changed = false;
        for (int y = 0; y < BUNKER_HEIGHT; y++) {
          for (int x = 0; x < BUNKER_WIDTH; x++) {
            Box cell = {b->x + (float)x, b->y + (float)y, 1.0f, 1.0f};
            if (b->cells[y][x] && box_overlap(a, cell)) {
              b->cells[y][x] = 0;
              changed = true;
            }
          }
        }
        if (changed) {
          b->version++;
        }
      }
    }
  }
}
