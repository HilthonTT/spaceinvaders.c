#include "input.h"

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

void input_update(float dt) {
  int pad = gamepad();

  key_pressed = GetKeyPressed();
  if (key_pressed != 0) {
    device = DEVICE_KEYBOARD;
  }
  Vector2 delta = GetMouseDelta();
  if (fabsf(delta.x) + fabsf(delta.y) > 2.0f ||
      IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    device = DEVICE_MOUSE;
  }
  if (pad >= 0 && GetGamepadButtonPressed() != GAMEPAD_BUTTON_UNKNOWN) {
    device = DEVICE_GAMEPAD;
  }

  /* Held gamepad directions repeat like keys do. */
  for (int d = 0; d < 4; d++) {
    bool down = pad_direction(pad, d);
    if (down && pad >= 0 && !stick_was[d]) {
      device = DEVICE_GAMEPAD;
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
    return (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
            IsKeyPressed(KEY_SPACE)) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN));
  case ACTION_BACK:
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT));
  case ACTION_PAUSE:
    return IsKeyPressed(KEY_ESCAPE) || binding_active(BIND_PAUSE, true) ||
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

  bool fire = binding_active(BIND_FIRE, false);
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
  out[0] = '\0';
  if (settings == NULL || size == 0) {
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
