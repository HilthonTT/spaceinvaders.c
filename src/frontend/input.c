#include "input.h"

#include "web.h"

#include <math.h>
#include <raylib.h>
#include <stdio.h>
#include <string.h>

static const float REPEAT_DELAY = 0.38f;
static const float REPEAT_RATE = 0.07f;
static const float STICK_DEAD_ZONE = 0.35f;

static Device device = DEVICE_KEYBOARD;
static float hold_time[4];
static bool repeat_fired[4];
static bool stick_was[4];
static char typed;
static int key_pressed;
static const Settings *settings;

/* The touch controls held this frame and last frame. */
static bool touch_now[TOUCH_COUNT];
static bool touch_before[TOUCH_COUNT];
static bool touch_enabled = false;
static bool touch_shown = false;
static float touch_scale = 1.0f;

/* A tap so quick that the finger went down and up between two frames,
   which raylib misses: it plays back as a press, then a release on the
   next frame. */
typedef enum {
  TAP_NONE,
  TAP_PRESS,
  TAP_RELEASE,
} QuickTap;
static QuickTap quick_tap = TAP_NONE;

void input_use_settings(const Settings *s) {
  settings = s;
}

/* Whether any key of binding is held, or pressed when pressed is set. */
static bool binding_active(Binding binding, bool pressed) {
  if (settings == NULL) {
    return false;
  }
  for (int k = 0; k < SETTINGS_KEYS; k++) {
    int key = settings->keys[binding][k];
    if (key != 0 && (pressed ? IsKeyPressed(key) : IsKeyDown(key))) {
      return true;
    }
  }
  return false;
}

static int gamepad(void) {
  for (int i = 0; i < 4; i++) {
    if (IsGamepadAvailable(i)) {
      return i;
    }
  }
  return -1;
}

static bool key_pressed_any(const int *keys, int count) {
  for (int i = 0; i < count; i++) {
    if (IsKeyPressed(keys[i]) || IsKeyPressedRepeat(keys[i])) {
      return true;
    }
  }
  return false;
}

static const int UP_KEYS[] = {KEY_UP, KEY_W};
static const int DOWN_KEYS[] = {KEY_DOWN, KEY_S};
static const int LEFT_KEYS[] = {KEY_LEFT, KEY_A};
static const int RIGHT_KEYS[] = {KEY_RIGHT, KEY_D};

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* Direction d (up, down, left, right) held on the gamepad. */
static bool pad_direction(int pad, int d) {
  if (pad < 0) {
    return false;
  }
  static const int BUTTONS[] = {
      GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_DOWN,
      GAMEPAD_BUTTON_LEFT_FACE_LEFT, GAMEPAD_BUTTON_LEFT_FACE_RIGHT};
  if (IsGamepadButtonDown(pad, BUTTONS[d])) {
    return true;
  }
  float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
  float y = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_Y);
  switch (d) {
  case 0:
    return y < -STICK_DEAD_ZONE;
  case 1:
    return y > STICK_DEAD_ZONE;
  case 2:
    return x < -STICK_DEAD_ZONE;
  default:
    return x > STICK_DEAD_ZONE;
  }
}

/* ---- Touch controls ---- */

void input_enable_touch(bool enabled) {
  touch_enabled = enabled;
}

bool input_touch_shown(void) {
  return touch_shown;
}

void input_assume_touch(void) {
  touch_shown = true;
  device = DEVICE_MOUSE;
}

void input_set_touch_scale(float scale) {
  touch_scale = scale > 0.0f ? scale : 1.0f;
}

/* The size the controls are built from: a share of the window's shorter
   side, so they suit a thumb on a phone held either way, within limits in
   page pixels so they stay a thumb's size on a tablet. The setting scales
   it. */
static float touch_unit(int w, int h) {
  static const float SIZES[TOUCH_SIZE_COUNT] = {0.8f, 1.0f, 1.25f};
  TouchSize size = settings != NULL ? settings->touch_size : TOUCH_SIZE_MEDIUM;
  float factor = size >= 0 && size < TOUCH_SIZE_COUNT ? SIZES[size] : SIZES[1];
  float side = (float)(w < h ? w : h) / touch_scale;
  return fminf(fmaxf(side * 0.09f, 28.0f), 56.0f) * factor * touch_scale;
}

static bool left_handed(void) {
  return settings != NULL && settings->touch_left_handed;
}

/* Where control goes for a right-handed player. */
static void place_right_handed(TouchControl control, int w, int h,
                               Vector2 *centre, float *radius) {
  float u = touch_unit(w, h);
  float margin = u * 0.7f;
  float move = u * 1.25f;
  float fw = (float)w;
  float fh = (float)h;

  switch (control) {
  case TOUCH_LEFT:
    *radius = move;
    *centre = (Vector2){margin + move, fh - margin - move};
    break;
  case TOUCH_RIGHT:
    *radius = move;
    *centre = (Vector2){margin + move * 3.0f + u * 0.4f, fh - margin - move};
    break;
  case TOUCH_FIRE:
    *radius = u * 1.6f;
    *centre = (Vector2){fw - margin - *radius, fh - margin - *radius};
    break;
  case TOUCH_PAUSE:
  case TOUCH_COUNT:
    /* The top right corner, clear of the score and high score; the wave
       number there is drawn under it only on screens the shape of the
       playfield. */
    *radius = u * 0.75f;
    *centre = (Vector2){fw - margin - *radius, margin + *radius};
    break;
  }
}

void input_touch_place(TouchControl control, int w, int h, Vector2 *centre,
                       float *radius) {
  /* Left handed, the move and fire buttons swap sides. The two move
     buttons swap places too, so the left one stays on the left. */
  bool swap = left_handed() && control != TOUCH_PAUSE;
  TouchControl mirror = control;
  if (swap && control == TOUCH_LEFT) {
    mirror = TOUCH_RIGHT;
  } else if (swap && control == TOUCH_RIGHT) {
    mirror = TOUCH_LEFT;
  }
  place_right_handed(mirror, w, h, centre, radius);
  if (swap) {
    centre->x = (float)w - centre->x;
  }
}

float input_touch_band(int w, int h) {
  Vector2 centre;
  float radius;
  input_touch_place(TOUCH_FIRE, w, h, &centre, &radius);
  return (float)h - (centre.y - radius) + touch_unit(w, h) * 0.3f;
}

static bool in_circle(Vector2 p, Vector2 centre, float radius) {
  float dx = p.x - centre.x;
  float dy = p.y - centre.y;
  return dx * dx + dy * dy <= radius * radius;
}

/* A finger anywhere on the left half of the window moves, toward the
   nearer of the two buttons, so a thumb can slide between them; anywhere
   on the right half fires. Left handed, the halves swap. Big targets matter
   more than tidy ones when the eyes are on the aliens. */
static void update_touch(void) {
  for (int i = 0; i < TOUCH_COUNT; i++) {
    touch_before[i] = touch_now[i];
    touch_now[i] = false;
  }
  if (!touch_enabled) {
    return;
  }

  int w = GetScreenWidth();
  int h = GetScreenHeight();
  Vector2 left;
  Vector2 right;
  Vector2 pause;
  float radius;
  float pause_radius;
  input_touch_place(TOUCH_LEFT, w, h, &left, &radius);
  input_touch_place(TOUCH_RIGHT, w, h, &right, &radius);
  input_touch_place(TOUCH_PAUSE, w, h, &pause, &pause_radius);
  float split = (left.x + right.x) / 2.0f;

  /* A quick tap was over before the frame began, so it counts where it
     ended, which raylib leaves as the mouse position. */
  int count = web_touch_count();
  bool tapped = quick_tap == TAP_PRESS;
  for (int t = 0; t < count + (tapped ? 1 : 0); t++) {
    Vector2 p = t < count ? (Vector2){web_touch_x(t), web_touch_y(t)}
                          : GetMousePosition();
    if (in_circle(p, pause, pause_radius * 1.4f)) {
      touch_now[TOUCH_PAUSE] = true;
    } else if ((p.x < (float)w / 2.0f) != left_handed()) {
      touch_now[p.x < split ? TOUCH_LEFT : TOUCH_RIGHT] = true;
    } else {
      touch_now[TOUCH_FIRE] = true;
    }
  }
}

bool input_touch_held(TouchControl control) {
  return control >= 0 && control < TOUCH_COUNT && touch_now[control];
}

static bool touch_pressed(TouchControl control) {
  return touch_now[control] && !touch_before[control];
}

bool input_click_pressed(void) {
  return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || quick_tap == TAP_PRESS;
}

bool input_click_down(void) {
  return IsMouseButtonDown(MOUSE_BUTTON_LEFT) || quick_tap == TAP_PRESS;
}

bool input_click_released(void) {
  return IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || quick_tap == TAP_RELEASE;
}

static void update_quick_tap(void) {
  quick_tap = quick_tap == TAP_PRESS ? TAP_RELEASE : TAP_NONE;
  bool raylib_saw = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
                    IsMouseButtonDown(MOUSE_BUTTON_LEFT) ||
                    IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
  if (web_take_quick_taps() > 0 && quick_tap == TAP_NONE && !raylib_saw) {
    quick_tap = TAP_PRESS;
  }
}

void input_update(float dt) {
  int pad = gamepad();
  update_quick_tap();

  key_pressed = GetKeyPressed();
  if (key_pressed != 0) {
    device = DEVICE_KEYBOARD;
  }
  Vector2 delta = GetMouseDelta();
  bool mouse_moved = fabsf(delta.x) + fabsf(delta.y) > 2.0f;
  if (mouse_moved || input_click_pressed()) {
    device = DEVICE_MOUSE;
  }
  bool pad_used =
      pad >= 0 && GetGamepadButtonPressed() != GAMEPAD_BUTTON_UNKNOWN;
  if (pad_used) {
    device = DEVICE_GAMEPAD;
  }

  /* A finger moves the mouse too, so only a mouse the browser saw move
     ends touch play. */
  if (web_touch_count() > 0 || quick_tap == TAP_PRESS) {
    touch_shown = true;
    device = DEVICE_MOUSE;
  } else if (key_pressed != 0 || pad_used ||
             (mouse_moved && web_cursor_on_page())) {
    touch_shown = false;
  }
  update_touch();

  /* Held gamepad directions repeat like keys do. */
  for (int d = 0; d < 4; d++) {
    bool down = pad_direction(pad, d);
    if (down && pad >= 0 && !stick_was[d]) {
      device = DEVICE_GAMEPAD;
      touch_shown = false;
    }
    repeat_fired[d] = false;
    if (!down) {
      hold_time[d] = 0.0f;
    } else {
      float before = hold_time[d];
      hold_time[d] += dt;
      if (before == 0.0f) {
        repeat_fired[d] = true;
      } else if (hold_time[d] >= REPEAT_DELAY) {
        float a = fmaxf(0.0f, before - REPEAT_DELAY);
        float b = hold_time[d] - REPEAT_DELAY;
        repeat_fired[d] =
            floorf(a / REPEAT_RATE) != floorf(b / REPEAT_RATE) || a == 0.0f;
      }
    }
    stick_was[d] = down;
  }

  typed = 0;
  int c;
  while ((c = GetCharPressed()) != 0) {
    if (c >= 'a' && c <= 'z') {
      typed = (char)(c - 'a' + 'A');
    } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) {
      typed = (char)c;
    }
  }
  /* A key held down goes on sending text, so without a new key press it is
     a repeat: a fire key held as the game ends is not an initial. */
  if (key_pressed == 0) {
    typed = 0;
  }
  /* Key presses without text, as from scripted input, still type. Text
     comes first since it follows the keyboard layout. */
  if (typed == 0) {
    for (int k = KEY_A; k <= KEY_Z && typed == 0; k++) {
      if (IsKeyPressed(k)) {
        typed = (char)('A' + (k - KEY_A));
      }
    }
    for (int k = KEY_ZERO; k <= KEY_NINE && typed == 0; k++) {
      if (IsKeyPressed(k)) {
        typed = (char)('0' + (k - KEY_ZERO));
      }
    }
  }
}

bool input_enter_pressed(void) {
  /* With Alt, Enter toggles fullscreen and nothing else. */
  return (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) &&
         !IsKeyDown(KEY_LEFT_ALT) && !IsKeyDown(KEY_RIGHT_ALT);
}

bool input_pressed(Action action) {
  int pad = gamepad();
  switch (action) {
  case ACTION_UP:
    return key_pressed_any(UP_KEYS, COUNT(UP_KEYS)) || repeat_fired[0];
  case ACTION_DOWN:
    return key_pressed_any(DOWN_KEYS, COUNT(DOWN_KEYS)) || repeat_fired[1];
  case ACTION_LEFT:
    return key_pressed_any(LEFT_KEYS, COUNT(LEFT_KEYS)) || repeat_fired[2];
  case ACTION_RIGHT:
    return key_pressed_any(RIGHT_KEYS, COUNT(RIGHT_KEYS)) || repeat_fired[3];
  case ACTION_CONFIRM:
    return input_enter_pressed() || IsKeyPressed(KEY_SPACE) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
  case ACTION_BACK:
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
  case ACTION_PAUSE:
    return IsKeyPressed(KEY_ESCAPE) || binding_active(BIND_PAUSE, true) ||
           touch_pressed(TOUCH_PAUSE) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT));
  case ACTION_COUNT:
    break;
  }
  return false;
}

bool input_pad_pressed(int button) {
  int pad = gamepad();
  return pad >= 0 && IsGamepadButtonPressed(pad, button);
}

GameInput input_game(void) {
  int pad = gamepad();
  float move = 0.0f;
  if (binding_active(BIND_LEFT, false)) {
    move -= 1.0f;
  }
  if (binding_active(BIND_RIGHT, false)) {
    move += 1.0f;
  }

  if (touch_now[TOUCH_LEFT]) {
    move -= 1.0f;
  }
  if (touch_now[TOUCH_RIGHT]) {
    move += 1.0f;
  }

  bool fire = binding_active(BIND_FIRE, false) || touch_now[TOUCH_FIRE];
  if (pad >= 0) {
    if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) {
      move -= 1.0f;
    }
    if (IsGamepadButtonDown(pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) {
      move += 1.0f;
    }
    float x = GetGamepadAxisMovement(pad, GAMEPAD_AXIS_LEFT_X);
    if (fabsf(x) > 0.2f) {
      move += x;
    }
    fire = fire || IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
           IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
           IsGamepadButtonDown(pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
  }

  return (GameInput){fmaxf(-1.0f, fminf(1.0f, move)), fire};
}

Device input_device(void) {
  return device;
}

char input_typed(void) {
  return typed;
}

int input_key_pressed(void) {
  return key_pressed;
}

const char *input_key_name(int key) {
  static char buf[16];
  static const struct {
    int key;
    const char *name;
  } NAMES[] = {
      {KEY_UP, "Up"},
      {KEY_DOWN, "Down"},
      {KEY_LEFT, "Left"},
      {KEY_RIGHT, "Right"},
      {KEY_SPACE, "Space"},
      {KEY_TAB, "Tab"},
      {KEY_BACKSPACE, "Bksp"},
      {KEY_DELETE, "Del"},
      {KEY_INSERT, "Ins"},
      {KEY_HOME, "Home"},
      {KEY_END, "End"},
      {KEY_PAGE_UP, "PgUp"},
      {KEY_PAGE_DOWN, "PgDn"},
      {KEY_LEFT_SHIFT, "Shift"},
      {KEY_RIGHT_SHIFT, "RShift"},
      {KEY_LEFT_CONTROL, "Ctrl"},
      {KEY_RIGHT_CONTROL, "RCtrl"},
      {KEY_LEFT_ALT, "Alt"},
      {KEY_RIGHT_ALT, "AltGr"},
      {KEY_CAPS_LOCK, "Caps"},
      {KEY_ESCAPE, "Esc"},
      {KEY_ENTER, "Enter"},
      {KEY_KP_ENTER, "NumEnter"},
      {KEY_KP_ADD, "Num+"},
      {KEY_KP_SUBTRACT, "Num-"},
      {KEY_KP_MULTIPLY, "Num*"},
      {KEY_KP_DIVIDE, "Num/"},
      {KEY_KP_DECIMAL, "Num."},
      {KEY_APOSTROPHE, "'"},
      {KEY_COMMA, ","},
      {KEY_MINUS, "-"},
      {KEY_PERIOD, "."},
      {KEY_SLASH, "/"},
      {KEY_SEMICOLON, ";"},
      {KEY_EQUAL, "="},
      {KEY_LEFT_BRACKET, "["},
      {KEY_RIGHT_BRACKET, "]"},
      {KEY_BACKSLASH, "\\"},
      {KEY_GRAVE, "`"},
  };

  if (key <= 0) {
    return "";
  }
  for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
    if (NAMES[i].key == key) {
      return NAMES[i].name;
    }
  }
  if ((key >= KEY_A && key <= KEY_Z) || (key >= KEY_ZERO && key <= KEY_NINE)) {
    snprintf(buf, sizeof(buf), "%c", (char)key);
  } else if (key >= KEY_KP_0 && key <= KEY_KP_9) {
    snprintf(buf, sizeof(buf), "Num%d", key - KEY_KP_0);
  } else if (key >= KEY_F1 && key <= KEY_F12) {
    snprintf(buf, sizeof(buf), "F%d", key - KEY_F1 + 1);
  } else {
    snprintf(buf, sizeof(buf), "#%d", key);
  }
  return buf;
}

bool input_key_reserved(int key) {
  return key == KEY_ESCAPE || key == KEY_ENTER || key == KEY_KP_ENTER ||
         key == KEY_F11 || key == KEY_BACKSPACE || key == KEY_DELETE;
}

const char *input_binding_label(Binding binding) {
  static const char *const LABELS[BIND_COUNT] = {"Move left", "Move right",
                                                 "Fire", "Pause"};
  return binding >= 0 && binding < BIND_COUNT ? LABELS[binding] : "";
}

int input_binding_first(Binding binding) {
  if (settings == NULL || binding < 0 || binding >= BIND_COUNT) {
    return 0;
  }
  for (int k = 0; k < SETTINGS_KEYS; k++) {
    if (settings->keys[binding][k] != 0) {
      return settings->keys[binding][k];
    }
  }
  return 0;
}

void input_binding_keys(Binding binding, char *out, size_t size) {
  size_t used = 0;
  if (size == 0) {
    return;
  }
  out[0] = '\0';
  if (settings == NULL) {
    return;
  }
  for (int k = 0; k < SETTINGS_KEYS; k++) {
    int key = settings->keys[binding][k];
    if (key == 0) {
      continue;
    }
    int n = snprintf(out + used, size - used, "%s%s", used > 0 ? " " : "",
                     input_key_name(key));
    if (n < 0 || (size_t)n >= size - used) {
      return;
    }
    used += (size_t)n;
  }
}
