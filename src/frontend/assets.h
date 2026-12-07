#ifndef SPACEINVADERS_ASSETS_H
#define SPACEINVADERS_ASSETS_H

#include <raylib.h>
#include <stdbool.h>

/* Every image, sound and font is built into the program (see the Makefile)
   and loaded from memory here. */

typedef enum {
  /* The aliens, mothership and alien bullets. */
  TEX_ALIENS,
  /* PICO-8 style sheet: player ship, boss, power-ups and the warning. */
  TEX_INVADERS,

  /* Pixel Adventure UI pack tiles. */
  TEX_PANEL,
  TEX_BUTTON,
  TEX_BUTTON_LIT,
  TEX_RIBBON_LEFT,
  TEX_RIBBON_MIDDLE,
  TEX_RIBBON_RIGHT,
  TEX_TOGGLE_ON,
  TEX_TOGGLE_OFF,
  TEX_CURSOR,
  TEX_CURSOR_HAND,

  TEX_EMOTE_LAUGH,
  TEX_EMOTE_EXCLAMATION,
  TEX_EMOTE_EXCLAMATIONS,
  TEX_EMOTE_ANGER,
  TEX_EMOTE_FACE_ANGRY,
  TEX_EMOTE_FACE_SAD,
  TEX_EMOTE_HEART,
  TEX_EMOTE_STARS,
  TEX_EMOTE_SWIRL,

  /* Input prompts. */
  TEX_KEY_SPACE,
  TEX_KEY_ESCAPE,
  TEX_KEY_ENTER,
  TEX_KEY_P,
  TEX_KEY_Z,
  TEX_KEY_A,
  TEX_KEY_D,
  TEX_KEY_ARROWS_HORIZONTAL,
  TEX_KEY_ARROW_UP,
  TEX_KEY_ARROW_DOWN,
  TEX_KEY_ARROW_LEFT,
  TEX_KEY_ARROW_RIGHT,
  TEX_PAD_A,
  TEX_PAD_B,
  TEX_PAD_MENU,
  TEX_PAD_DPAD_HORIZONTAL,
  TEX_PAD_DPAD_VERTICAL,
  TEX_COUNT,
} Tex;

typedef enum {
  SFX_SHOOT,
  SFX_ALIEN_SHOOT,
  SFX_ALIEN_DIE,
  SFX_PLAYER_DIE,
  SFX_UFO_DIE,
  SFX_BUNKER_HIT,
  SFX_POWERUP,
  SFX_SHIELD_HIT,
  SFX_BOSS_HIT,
  SFX_BOSS_DIE,
  SFX_WARNING,
  SFX_WAVE_START,
  SFX_UI_MOVE,
  SFX_UI_SELECT,
  SFX_UI_BACK,
  /* Made at load time: the four notes of the march and a jingle. */
  SFX_BEAT,
  SFX_BEAT_LAST = SFX_BEAT + 3,
  SFX_EXTRA_LIFE,
  SFX_COUNT,
} Sfx;

/* What the boss music should do. */
typedef enum {
  /* Stopped, starting from the top next time. */
  MUSIC_OFF,
  /* Held where it is, as the game is paused. */
  MUSIC_PAUSED,
  MUSIC_ON,
} MusicMode;

/* Copies of each sound, so quick repeats overlap instead of cutting off. */
enum { SFX_VOICES = 3 };

typedef struct {
  Texture2D textures[TEX_COUNT];
  Sound sounds[SFX_COUNT][SFX_VOICES];
  int next_voice[SFX_COUNT];
  /* Relative loudness of each effect. */
  float gain[SFX_COUNT];
  /* The mothership's hum, looped while it flies. */
  Music ufo_hum;
  bool has_hum;
  bool hum_playing;
  /* The boss music, made at load time; boss_wav holds the WAV file it
     streams from. */
  Music boss_music;
  unsigned char *boss_wav;
  bool has_music;
  MusicMode music_mode;
  bool audio;
  /* 0 to 1. */
  float sfx_volume;
  float beat_volume;
} Assets;

/* Needs a window; opens the audio device if it can. */
void assets_load(Assets *assets);

void assets_unload(Assets *assets);

void assets_play(Assets *assets, Sfx sfx);

/* Same, slightly detuned by pitch (1 is unchanged). */
void assets_play_pitched(Assets *assets, Sfx sfx, float pitch);

/* Keeps the mothership hum playing while on. Call once a frame. */
void assets_update_hum(Assets *assets, bool on);

/* Plays, pauses or stops the boss music, at level (0 to 1) of the beat
   volume, for fading out. Call once a frame. */
void assets_update_music(Assets *assets, MusicMode mode, float level);

#endif
