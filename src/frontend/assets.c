#include "assets.h"

#include "assets_data.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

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
  /* The share of each cycle the square wave is high; 0 means a half. */
  float duty;
  /* Loudness, relative to the rest; 0 means 1. */
  float gain;
  /* White noise instead of a note, for a hi-hat. */
  bool noise;
} Note;

/* Mixes square wave notes with a quick decay into samples. */
static void mix_notes(short *samples, unsigned frames, const Note *notes,
                      int count, float volume) {
  unsigned noise = 0x2545f491u;
  for (int i = 0; i < count; i++) {
    const Note *n = &notes[i];
    float duty = n->duty > 0.0f ? n->duty : 0.5f;
    float gain = n->gain > 0.0f ? n->gain : 1.0f;
    unsigned first = (unsigned)(n->start * SAMPLE_RATE_F);
    unsigned len = (unsigned)(n->length * SAMPLE_RATE_F);
    for (unsigned s = 0; s < len && first + s < frames; s++) {
      float t = (float)s / SAMPLE_RATE_F;
      float wave;
      if (n->noise) {
        noise ^= noise << 13;
        noise ^= noise >> 17;
        noise ^= noise << 5;
        wave = (float)(noise & 0xffffu) / 32768.0f - 1.0f;
      } else {
        float phase = fmodf(t * n->hz, 1.0f);
        wave = phase < duty ? 1.0f : -1.0f;
      }
      /* A soft attack avoids clicks; the decay gives a plucked thump. */
      float env = fminf(1.0f, t * 400.0f) * expf(-t * 9.0f / n->length);
      float v =
          (float)samples[first + s] + wave * env * volume * gain * 12000.0f;
      samples[first + s] = (short)fmaxf(-32767.0f, fminf(32767.0f, v));
    }
  }
}

/* Notes mixed into one sound. */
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
  mix_notes(samples, frames, notes, count, volume);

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

/* ---- The boss music ---- */

enum {
  /* Eighth notes to a bar, bars to a pass through the chords, and
     passes to the loop. */
  BAR_EIGHTHS = 8,
  PASS_BARS = 4,
  LOOP_PASSES = 2,
  LOOP_EIGHTHS = BAR_EIGHTHS * PASS_BARS * LOOP_PASSES,
  /* Bass, arpeggio or melody, and hi-hat for each eighth. */
  MUSIC_NOTES = LOOP_EIGHTHS * 3,
};

/* 150 beats a minute. */
static const float EIGHTH = 0.2f;

/* Writes 16-bit mono samples as a WAV file in memory, which raylib can
   stream as music and loop without a gap. */
static unsigned char *make_wav(const short *samples, unsigned frames,
                               int *size) {
  unsigned data = frames * 2u;
  unsigned char *wav = malloc(44u + data);
  if (wav == NULL) {
    return NULL;
  }
  unsigned char *p = wav;
#define PUT_TEXT(t) (memcpy(p, t, 4), p += 4)
#define PUT_U32(v)                                                             \
  (p[0] = (unsigned char)(v), p[1] = (unsigned char)((v) >> 8),                \
   p[2] = (unsigned char)((v) >> 16), p[3] = (unsigned char)((v) >> 24),       \
   p += 4)
#define PUT_U16(v)                                                             \
  (p[0] = (unsigned char)(v), p[1] = (unsigned char)((v) >> 8), p += 2)
  PUT_TEXT("RIFF");
  PUT_U32(36u + data);
  PUT_TEXT("WAVE");
  PUT_TEXT("fmt ");
  PUT_U32(16u);
  PUT_U16(1u);
  PUT_U16(1u);
  PUT_U32((unsigned)SAMPLE_RATE);
  PUT_U32((unsigned)SAMPLE_RATE * 2u);
  PUT_U16(2u);
  PUT_U16(16u);
  PUT_TEXT("data");
  PUT_U32(data);
#undef PUT_TEXT
#undef PUT_U32
#undef PUT_U16
  for (unsigned i = 0; i < frames; i++) {
    unsigned v = (unsigned)(unsigned short)samples[i];
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p += 2;
  }
  *size = (int)(44u + data);
  return wav;
}

/* A tense loop in A minor: a pumping bass under an arpeggio, then the
   same chords under a slower melody. */
static void make_boss_music(Assets *a) {
  /* The chords of each pass: A minor twice, F, then E to lead back. */
  static const float ROOTS[PASS_BARS] = {110.0f, 110.0f, 87.31f, 82.41f};
  /* The note a step under each bar's last octave. */
  static const float PASSING[PASS_BARS] = {196.0f, 196.0f, 155.56f, 146.83f};
  static const float ARPEGGIOS[PASS_BARS][BAR_EIGHTHS] = {
      {440.0f, 523.25f, 659.26f, 523.25f, 440.0f, 523.25f, 659.26f, 880.0f},
      {440.0f, 523.25f, 659.26f, 523.25f, 440.0f, 523.25f, 659.26f, 523.25f},
      {349.23f, 440.0f, 523.25f, 440.0f, 349.23f, 440.0f, 523.25f, 698.46f},
      {329.63f, 415.3f, 493.88f, 415.3f, 329.63f, 415.3f, 493.88f, 659.26f},
  };
  /* Two notes a bar in the second pass. */
  static const float MELODY[PASS_BARS][2] = {
      {659.26f, 523.25f},
      {587.33f, 659.26f},
      {698.46f, 523.25f},
      {493.88f, 415.3f},
  };

  static Note notes[MUSIC_NOTES];
  int n = 0;
  for (int e = 0; e < LOOP_EIGHTHS; e++) {
    int pass = e / (BAR_EIGHTHS * PASS_BARS);
    int bar = e / BAR_EIGHTHS % PASS_BARS;
    int step = e % BAR_EIGHTHS;
    float at = (float)e * EIGHTH;
    float root = ROOTS[bar];
    /* Root, root, octave, and so on, with a passing note near the end. */
    static const int SHAPE[BAR_EIGHTHS] = {0, 0, 1, 0, 0, 1, 2, 1};
    float bass = SHAPE[step] == 0   ? root
                 : SHAPE[step] == 1 ? root * 2.0f
                                    : PASSING[bar];
    notes[n++] = (Note){at, EIGHTH, bass, 0.5f, 0.45f, false};
    if (pass == 0) {
      notes[n++] = (Note){at, EIGHTH, ARPEGGIOS[bar][step], 0.25f, 0.2f, false};
    } else if (step % 4 == 0) {
      notes[n++] =
          (Note){at, EIGHTH * 4.0f, MELODY[bar][step / 4], 0.25f, 0.3f, false};
    } else {
      /* A quiet echo of the arpeggio under the melody. */
      notes[n++] =
          (Note){at, EIGHTH, ARPEGGIOS[bar][step] / 2.0f, 0.25f, 0.1f, false};
    }
    notes[n++] = (Note){at + (step % 2 == 1 ? 0.0f : EIGHTH * 0.5f),
                        0.05f,
                        0.0f,
                        0.0f,
                        step % 2 == 1 ? 0.14f : 0.07f,
                        true};
  }

  unsigned frames = (unsigned)((float)LOOP_EIGHTHS * EIGHTH * SAMPLE_RATE_F);
  short *samples = calloc(frames, sizeof(short));
  if (samples == NULL) {
    return;
  }
  mix_notes(samples, frames, notes, n, 1.0f);
  int size = 0;
  a->boss_wav = make_wav(samples, frames, &size);
  free(samples);
  if (a->boss_wav == NULL) {
    return;
  }
  a->boss_music = LoadMusicStreamFromMemory(".wav", a->boss_wav, size);
  a->has_music = IsMusicValid(a->boss_music);
  if (a->has_music) {
    a->boss_music.looping = true;
  }
}

static void make_synth_sounds(Assets *a) {
  /* The march: four falling notes, one per step. */
  static const float BEAT_HZ[] = {98.0f, 87.3f, 82.4f, 73.4f};
  for (int i = 0; i < 4; i++) {
    Note note = {.start = 0.0f, .length = 0.16f, .hz = BEAT_HZ[i]};
    a->sounds[SFX_BEAT + i][0] = synth(&note, 1, 0.8f);
    a->gain[SFX_BEAT + i] = 0.7f;
  }

  static const Note JINGLE[] = {
      {.start = 0.00f, .length = 0.10f, .hz = 523.3f},
      {.start = 0.07f, .length = 0.10f, .hz = 659.3f},
      {.start = 0.14f, .length = 0.10f, .hz = 784.0f},
      {.start = 0.21f, .length = 0.30f, .hz = 1046.5f},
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
  make_boss_music(a);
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
    if (a->has_music) {
      UnloadMusicStream(a->boss_music);
    }
    free(a->boss_wav);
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
  float volume = (beat ? a->beat_volume : a->sfx_volume) * a->gain[sfx];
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

void assets_update_music(Assets *a, MusicMode mode, float level) {
  if (!a->audio || !a->has_music) {
    return;
  }
  if (mode != a->music_mode) {
    switch (mode) {
    case MUSIC_OFF:
      StopMusicStream(a->boss_music);
      a->music_mode = MUSIC_OFF;
      break;
    case MUSIC_PAUSED:
      /* Music that has not started stays stopped. */
      if (a->music_mode == MUSIC_ON) {
        PauseMusicStream(a->boss_music);
        a->music_mode = MUSIC_PAUSED;
      }
      break;
    case MUSIC_ON:
      if (a->music_mode == MUSIC_PAUSED) {
        ResumeMusicStream(a->boss_music);
      } else {
        PlayMusicStream(a->boss_music);
      }
      a->music_mode = MUSIC_ON;
      break;
    }
  }
  if (a->music_mode == MUSIC_ON) {
    SetMusicVolume(a->boss_music,
                   a->beat_volume * 0.5f * fmaxf(0.0f, fminf(1.0f, level)));
    UpdateMusicStream(a->boss_music);
  }
}
