#include "web.h"

#if WEB_BUILD
#include <emscripten.h>

/* The rest are in web/library.js. */

static bool storage_ready = false;

EMSCRIPTEN_KEEPALIVE void web_storage_ready(void) {
  storage_ready = true;
}

bool web_storage_is_ready(void) {
  return storage_ready;
}
#else
void web_init(void) {
}

bool web_storage_is_ready(void) {
  return true;
}

void web_persist(void) {
}

bool web_is_fullscreen(void) {
  return false;
}

void web_set_fullscreen(bool on) {
  (void)on;
}

bool web_fullscreen_refused(void) {
  return false;
}

bool web_cursor_on_page(void) {
  return true;
}

int web_touch_count(void) {
  return 0;
}

float web_touch_x(int i) {
  (void)i;
  return 0.0f;
}

float web_touch_y(int i) {
  (void)i;
  return 0.0f;
}

bool web_touch_screen(void) {
  return false;
}

int web_take_quick_taps(void) {
  return 0;
}
#endif
