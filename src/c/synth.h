#pragma once
#include <pebble.h>

// Plays SpeakerNotes as samples, 16 kHz, 16 bits. The firmware can play notes by itself,
// but it starts and stops every one at full strength, which ticks. Here a note swells and
// fades in 1.5 to 12 ms, and several sounds can be heard at once.
#define SYNTH_RATE 16000
#define SYNTH_VOICES 12

typedef struct {
  const SpeakerNote *notes;     // NULL = free
  uint16_t count, i;
  int32_t left;                 // samples of this note still to come
  uint32_t phase, inc;          // a full turn is 2^32
  int32_t amp, amp_to;          // Q15
  int16_t env, ramp;            // 0..ramp
  uint8_t wave;
  bool glide, dying;
  const SpeakerSample *smp;     // plays this instead of a wave, or NULL
  uint32_t pos, step;           // Q16, in it
  int32_t rest;                 // samples of silence after this note: the sample was shorter
  uint32_t group;
  uint16_t gain;                // Q8
} Voice;

typedef struct { Voice v[SYNTH_VOICES]; int16_t sine[257]; } Synth;

void synth_init(Synth *s);
// The notes must stay where they are until the voice is done.
void synth_play(Synth *s, uint32_t group, const SpeakerTrack *t, int gain_q8);
void synth_hush(Synth *s, uint32_t group);          // a quick fade; group 0 = everything
bool synth_busy(const Synth *s);
void synth_render(Synth *s, int16_t *out, int n);
