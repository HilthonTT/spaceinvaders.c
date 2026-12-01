#include "assets.h"

#include "assets_data.h"

#include <math.h>
#include <stdlib.h>

typedef struct {
  const unsigned char *data;
  int size;
} Embedded;

// clang-format off
#define EMBED(name) {name, (int)sizeof(name)}
// clang-format on

static const Embedded TEXTURE_FILES[TEX_COUNT] = {
    [TEX_ALIENS] = EMBED(ASSET_ALIENS_PNG),
    [TEX_INVADERS] = EMBED(ASSET_INVADERS_PNG),
    [TEX_PANEL] = EMBED(ASSET_PANEL_PNG),
    [TEX_BUTTON] = EMBED(ASSET_BUTTON_PNG),
    [TEX_BUTTON_LIT] = EMBED(ASSET_BUTTON_LIT_PNG),
    [TEX_RIBBON_LEFT] = EMBED(ASSET_RIBBON_LEFT_PNG),
    [TEX_RIBBON_MIDDLE] = EMBED(ASSET_RIBBON_MIDDLE_PNG),
    [TEX_RIBBON_RIGHT] = EMBED(ASSET_RIBBON_RIGHT_PNG),
    [TEX_TOGGLE_ON] = EMBED(ASSET_TOGGLE_ON_PNG),
    [TEX_TOGGLE_OFF] = EMBED(ASSET_TOGGLE_OFF_PNG),
    [TEX_CURSOR] = EMBED(ASSET_CURSOR_POINTER_PNG),
    [TEX_CURSOR_HAND] = EMBED(ASSET_CURSOR_HAND_PNG),
    [TEX_EMOTE_LAUGH] = EMBED(ASSET_EMOTE_LAUGH_PNG),
    [TEX_EMOTE_EXCLAMATION] = EMBED(ASSET_EMOTE_EXCLAMATION_PNG),
    [TEX_EMOTE_EXCLAMATIONS] = EMBED(ASSET_EMOTE_EXCLAMATIONS_PNG),
    [TEX_EMOTE_ANGER] = EMBED(ASSET_EMOTE_ANGER_PNG),
    [TEX_EMOTE_FACE_ANGRY] = EMBED(ASSET_EMOTE_FACE_ANGRY_PNG),
    [TEX_EMOTE_FACE_SAD] = EMBED(ASSET_EMOTE_FACE_SAD_PNG),
    [TEX_EMOTE_HEART] = EMBED(ASSET_EMOTE_HEART_PNG),
    [TEX_EMOTE_STARS] = EMBED(ASSET_EMOTE_STARS_PNG),
    [TEX_EMOTE_SWIRL] = EMBED(ASSET_EMOTE_SWIRL_PNG),
    [TEX_KEY_SPACE] = EMBED(ASSET_KEY_SPACE_PNG),
    [TEX_KEY_ESCAPE] = EMBED(ASSET_KEY_ESCAPE_PNG),
    [TEX_KEY_ENTER] = EMBED(ASSET_KEY_ENTER_PNG),
    [TEX_KEY_P] = EMBED(ASSET_KEY_P_PNG),
    [TEX_KEY_Z] = EMBED(ASSET_KEY_Z_PNG),
    [TEX_KEY_A] = EMBED(ASSET_KEY_A_PNG),
    [TEX_KEY_D] = EMBED(ASSET_KEY_D_PNG),
    [TEX_KEY_ARROWS_HORIZONTAL] = EMBED(ASSET_KEY_ARROWS_HORIZONTAL_PNG),
    [TEX_KEY_ARROW_UP] = EMBED(ASSET_KEY_ARROW_UP_PNG),
    [TEX_KEY_ARROW_DOWN] = EMBED(ASSET_KEY_ARROW_DOWN_PNG),
    [TEX_KEY_ARROW_LEFT] = EMBED(ASSET_KEY_ARROW_LEFT_PNG),
    [TEX_KEY_ARROW_RIGHT] = EMBED(ASSET_KEY_ARROW_RIGHT_PNG),
    [TEX_PAD_A] = EMBED(ASSET_PAD_A_PNG),
    [TEX_PAD_B] = EMBED(ASSET_PAD_B_PNG),
    [TEX_PAD_MENU] = EMBED(ASSET_PAD_MENU_PNG),
    [TEX_PAD_DPAD_HORIZONTAL] = EMBED(ASSET_PAD_DPAD_HORIZONTAL_PNG),
    [TEX_PAD_DPAD_VERTICAL] = EMBED(ASSET_PAD_DPAD_VERTICAL_PNG),
};

typedef struct {
  Embedded file;
  float gain;
} SoundFile;

static const SoundFile SOUND_FILES[SFX_BEAT] = {
    [SFX_SHOOT] = {EMBED(ASSET_SHOOT_OGG), 0.45f},
    [SFX_ALIEN_SHOOT] = {EMBED(ASSET_ALIEN_SHOOT_OGG), 0.25f},
    [SFX_ALIEN_DIE] = {EMBED(ASSET_ALIEN_DIE_OGG), 0.55f},
    [SFX_PLAYER_DIE] = {EMBED(ASSET_PLAYER_DIE_OGG), 1.0f},
    [SFX_UFO_DIE] = {EMBED(ASSET_UFO_DIE_OGG), 0.8f},
    [SFX_BUNKER_HIT] = {EMBED(ASSET_BUNKER_HIT_OGG), 0.3f},
    [SFX_POWERUP] = {EMBED(ASSET_POWERUP_OGG), 0.7f},
    [SFX_SHIELD_HIT] = {EMBED(ASSET_SHIELD_HIT_OGG), 0.8f},
    [SFX_BOSS_HIT] = {EMBED(ASSET_BOSS_HIT_OGG), 0.35f},
    [SFX_BOSS_DIE] = {EMBED(ASSET_BOSS_DIE_OGG), 1.0f},
    [SFX_WARNING] = {EMBED(ASSET_WARNING_OGG), 0.6f},
    [SFX_WAVE_START] = {EMBED(ASSET_WAVE_START_OGG), 0.5f},
    [SFX_UI_MOVE] = {EMBED(ASSET_UI_MOVE_OGG), 0.35f},
    [SFX_UI_SELECT] = {EMBED(ASSET_UI_SELECT_OGG), 0.5f},
    [SFX_UI_BACK] = {EMBED(ASSET_UI_BACK_OGG), 0.45f},
};

/* ---- Synthesised sounds ---- */

enum { SAMPLE_RATE = 22050 };

/* SAMPLE_RATE as a float, since clang warns about float-enum arithmetic. */
static const float SAMPLE_RATE_F = (float)SAMPLE_RATE;

typedef struct {
  float start;
  float length;
  float hz;
} Note;

/* Square wave notes with a quick decay, mixed into one sound. */
static Sound synth(const Note *notes, int count, float volume) {
  float end = 0.0f;
  for (int i = 0; i < count; i++) {
    end = fmaxf(end, notes[i].start + notes[i].length);
  }
  unsigned frames = (unsigned)(end * SAMPLE_RATE_F) + 1;
  short *samples = calloc(frames, sizeof(short));
  if (samples == NULL) {
    return (Sound){0};
  }

  for (int i = 0; i < count; i++) {
    const Note *n = &notes[i];
    unsigned first = (unsigned)(n->start * SAMPLE_RATE_F);
    unsigned len = (unsigned)(n->length * SAMPLE_RATE_F);
    for (unsigned s = 0; s < len && first + s < frames; s++) {
      float t = (float)s / SAMPLE_RATE_F;
      float phase = fmodf(t * n->hz, 1.0f);
      float wave = phase < 0.5f ? 1.0f : -1.0f;
      /* A soft attack avoids clicks; the decay gives a plucked thump. */
      float env = fminf(1.0f, t * 400.0f) * expf(-t * 9.0f / n->length);
      float v = (float)samples[first + s] + wave * env * volume * 12000.0f;
      samples[first + s] = (short)fmaxf(-32767.0f, fminf(32767.0f, v));
    }
  }

  Wave wave = {
      .frameCount = frames,
      .sampleRate = SAMPLE_RATE,
      .sampleSize = 16,
      .channels = 1,
      .data = samples,
  };
  Sound sound = LoadSoundFromWave(wave);
  free(samples);
  return sound;
}

static void make_synth_sounds(Assets *a) {
  /* The march: four falling notes, one per step. */
  static const float BEAT_HZ[] = {98.0f, 87.3f, 82.4f, 73.4f};
  for (int i = 0; i < 4; i++) {
    Note note = {0.0f, 0.16f, BEAT_HZ[i]};
    a->sounds[SFX_BEAT + i][0] = synth(&note, 1, 0.8f);
    a->gain[SFX_BEAT + i] = 0.7f;
  }

  static const Note JINGLE[] = {
      {0.00f, 0.10f, 523.3f},
      {0.07f, 0.10f, 659.3f},
      {0.14f, 0.10f, 784.0f},
      {0.21f, 0.30f, 1046.5f},
  };
  a->sounds[SFX_EXTRA_LIFE][0] =
      synth(JINGLE, (int)(sizeof(JINGLE) / sizeof(JINGLE[0])), 0.35f);
  a->gain[SFX_EXTRA_LIFE] = 0.6f;
}

/* ---- Loading ---- */

static Texture2D load_texture(Tex id) {
  const Embedded *e = &TEXTURE_FILES[id];
  Image image = LoadImageFromMemory(".png", e->data, e->size);
  if (id == TEX_INVADERS) {
    /* The PICO-8 sheet has an opaque black background. */
    ImageFormat(&image, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageColorReplace(&image, (Color){0, 0, 0, 255}, BLANK);
  }
  Texture2D texture = LoadTextureFromImage(image);
  UnloadImage(image);

  /* Everything is pixel art and stays sharp, except the input prompts,
     which are drawn smaller than their 64 pixels and are smoothed. */
  bool prompt = id >= TEX_KEY_SPACE && id <= TEX_PAD_DPAD_VERTICAL;
  if (prompt) {
    GenTextureMipmaps(&texture);
  }
  SetTextureFilter(texture,
                   prompt ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_POINT);
  return texture;
}

void assets_load(Assets *a) {
  for (int i = 0; i < TEX_COUNT; i++) {
    a->textures[i] = load_texture((Tex)i);
  }

  InitAudioDevice();
  a->audio = IsAudioDeviceReady();
  if (!a->audio) {
    return;
  }

  for (int i = 0; i < SFX_BEAT; i++) {
    const SoundFile *f = &SOUND_FILES[i];
    Wave wave = LoadWaveFromMemory(".ogg", f->file.data, f->file.size);
    a->sounds[i][0] = LoadSoundFromWave(wave);
    UnloadWave(wave);
    a->gain[i] = f->gain;
  }
  make_synth_sounds(a);

  for (int i = 0; i < SFX_COUNT; i++) {
    for (int v = 1; v < SFX_VOICES; v++) {
      a->sounds[i][v] = LoadSoundAlias(a->sounds[i][0]);
    }
  }

  a->ufo_hum = LoadMusicStreamFromMemory(".ogg", ASSET_UFO_OGG,
                                         (int)sizeof(ASSET_UFO_OGG));
  a->has_hum = IsMusicValid(a->ufo_hum);
  if (a->has_hum) {
    a->ufo_hum.looping = true;
  }
}

void assets_unload(Assets *a) {
  if (a->audio) {
    for (int i = 0; i < SFX_COUNT; i++) {
      for (int v = 1; v < SFX_VOICES; v++) {
        UnloadSoundAlias(a->sounds[i][v]);
      }
      UnloadSound(a->sounds[i][0]);
    }
    if (a->has_hum) {
      UnloadMusicStream(a->ufo_hum);
    }
    CloseAudioDevice();
  }
  for (int i = 0; i < TEX_COUNT; i++) {
    UnloadTexture(a->textures[i]);
  }
}

void assets_play_pitched(Assets *a, Sfx sfx, float pitch) {
  if (!a->audio) {
    return;
  }
  bool beat = (sfx >= SFX_BEAT && sfx <= SFX_BEAT_LAST);
  float volume = (beat ? a->music_volume : a->sfx_volume) * a->gain[sfx];
  if (volume <= 0.0f) {
    return;
  }
  Sound s = a->sounds[sfx][a->next_voice[sfx]];
  a->next_voice[sfx] = (a->next_voice[sfx] + 1) % SFX_VOICES;
  SetSoundVolume(s, volume);
  SetSoundPitch(s, pitch);
  PlaySound(s);
}

void assets_play(Assets *a, Sfx sfx) {
  assets_play_pitched(a, sfx, 1.0f);
}

void assets_update_hum(Assets *a, bool on) {
  if (!a->audio || !a->has_hum) {
    return;
  }
  on = on && a->sfx_volume > 0.0f;
  if (on && !a->hum_playing) {
    PlayMusicStream(a->ufo_hum);
    a->hum_playing = true;
  } else if (!on && a->hum_playing) {
    StopMusicStream(a->ufo_hum);
    a->hum_playing = false;
  }
  if (a->hum_playing) {
    SetMusicVolume(a->ufo_hum, a->sfx_volume * 0.35f);
    UpdateMusicStream(a->ufo_hum);
  }
}
