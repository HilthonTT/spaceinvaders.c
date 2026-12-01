#include "input.h"

#include <math.h>
#include <raylib.h>

static const float REPEAT_DELAY = 0.38f;
static const float REPEAT_RATE = 0.07f;
static const float STICK_DEAD_ZONE = 0.35f;

static Device device = DEVICE_KEYBOARD;
static float hold_time[4];
static bool repeat_fired[4];
static bool stick_was[4];
static char typed;

static int gamepad(void) {
  for (int i = 0; i < 4; i++) {
    if (IsGamepadAvailable(i)) {
      return i;
    }
  }
  return -1;
}

static bool key_down_any(const int *keys, int count) {
  for (int i = 0; i < count; i++) {
    if (IsKeyDown(keys[i])) {
      return true;
    }
  }
  return false;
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
static const int FIRE_KEYS[] = {KEY_SPACE, KEY_Z, KEY_J, KEY_UP, KEY_W};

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

  if (GetKeyPressed() != 0) {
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
    return IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) ||
           (pad >= 0 &&
            IsGamepadButtonPressed(pad, GAMEPAD_BUTTON_MIDDLE_RIGHT));
  case ACTION_COUNT:
    break;
  }
  return false;
}

GameInput input_game(void) {
  int pad = gamepad();
  float move = 0.0f;
  if (key_down_any(LEFT_KEYS, COUNT(LEFT_KEYS))) {
    move -= 1.0f;
  }
  if (key_down_any(RIGHT_KEYS, COUNT(RIGHT_KEYS))) {
    move += 1.0f;
  }

  bool fire = key_down_any(FIRE_KEYS, COUNT(FIRE_KEYS));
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
