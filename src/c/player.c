#include "player.h"

// PLAYER_MUTE: never touches the speaker, for the emulator, which has none. Nor has the Round 2.
#if defined(PLAYER_MUTE) || !defined(PBL_SPEAKER)
void player_play(const SpeakerTrack *t, int n, int vol, int top, int keep) {}
void player_stop(void) {}
void player_poll(void) {}
void player_end(void) {}
#else
#include "synth.h"

// One stream of samples, made by synth.c. It stays open for a while after a sound,
// because a Time 2 switches its amplifier off with a faint tick each time one ends.
//
// What the firmware does with it, every 32 ms: it takes all there is, up to 128 ms, and
// when it finds nothing it adds 32 ms of silence, even if it still has sound in hand. So
// during a sound at least 65 ms must be waiting, plus what is used up while the game
// draws and cannot make more. Beyond that it would only make a sound come later.
#define NEED_MS 72
#define LEAST_MS 104
#define MOST_MS 184
#define IDLE_MS (-32)           // after a silence the firmware may have nothing left, and be about to add some
#define REST_MS 1500
#define BLOCK_MS 8
#define BLOCK (SYNTH_RATE * BLOCK_MS / 1000)

static Synth s_synth;
static bool s_open;
static AppTimer *s_pump;
static uint32_t s_t0;           // when the stream began, by the clock
static uint32_t s_made;         // ms made since then
static uint32_t s_heard;        // when there was last something to play
static uint32_t s_polled;
static int s_slow = 48 * 1024;  // the longest the game was away lately, * 1024
static int s_top;
static uint32_t s_group;        // of the last sound

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static void closed(void) {
  if (s_pump) app_timer_cancel(s_pump);
  s_pump = NULL;
  s_open = false;
}

// How many ms of sound are waiting.
static int ahead(void) {
  int32_t a = (int32_t)(s_made - (now_ms() - s_t0));
  if (s_made && (a < IDLE_MS || a > 1000)) {   // silence came in between, or the clock was set
    a = IDLE_MS;
    s_t0 = now_ms() + a - s_made;
  }
  return a;
}

// Makes sound until enough is waiting, and at least `least` blocks.
static void make(int least) {
  // Handed over 40 ms at a time: the firmware may come by while we are still at it, and
  // must not find less than the 32 ms it takes.
  static int16_t out[BLOCK * 5];
  int lead = NEED_MS + s_slow / 1024;
  lead = lead < LEAST_MS ? LEAST_MS : lead > MOST_MS ? MOST_MS : lead;
  for (int a = ahead(); synth_busy(&s_synth) && (a < lead || least > 0);) {
    int n = 0;
    for (; n < 5 && synth_busy(&s_synth) && (a < lead || least > 0); n++, a += BLOCK_MS, least--) synth_render(&s_synth, out + n * BLOCK, BLOCK);
    speaker_stream_write(out, n * BLOCK * sizeof(int16_t));    // there is room for 256 ms
    s_made += n * BLOCK_MS;
    s_heard = now_ms();
  }
}

static void pump(void *ctx) {
  s_pump = NULL;
  player_poll();
}

void player_poll(void) {
  if (!s_open) return;
  if (speaker_get_status() == SpeakerStatusIdle) {   // something more important took the speaker
    closed();
    return;
  }
  uint32_t now = now_ms();
  int gap = (int)(now - s_polled);
  s_polled = now;
  if (gap >= 0 && gap < 200) s_slow = gap * 1024 > s_slow ? gap * 1024 : s_slow - (s_slow - gap * 1024) / 1024;
  make(0);
  // Not `now`: s_heard may be later than that, and then this would close it at once.
  if (!synth_busy(&s_synth) && now_ms() - s_heard > REST_MS) {
    speaker_stop();             // only silence is left
    closed();
    return;
  }
  if (!s_pump) s_pump = app_timer_register(15, pump, NULL);
}

void player_play(const SpeakerTrack *t, int n, int vol, int top, int keep) {
  if (vol <= 0) return;
  if (s_open && speaker_get_status() != SpeakerStatusPlaying) closed();
  int volume = top + 4 > 100 ? 100 : top + 4;        // 1.4 dB up, and the synth as much down, to have room for more voices
  if (!s_open) {
    if (!speaker_stream_open(SpeakerPcmFormat_16kHz_16bit, s_top = volume)) return;
    synth_init(&s_synth);
    s_open = true;
    s_t0 = s_heard = s_polled = now_ms();
    s_made = 0;
  } else if (volume != s_top) {
    speaker_set_volume(s_top = volume);
  }
  // The same sound again starts over; the oldest ones make room.
  for (int i = 0; i < SYNTH_VOICES; i++) {
    Voice *v = &s_synth.v[i];
    if (v->notes && !v->dying && v->notes == t[0].notes) synth_hush(&s_synth, v->group);
  }
  for (;;) {
    uint32_t oldest = 0;
    int others = 0;
    for (int i = 0; i < SYNTH_VOICES; i++) {
      Voice *v = &s_synth.v[i];
      if (!v->notes || v->dying) continue;
      bool counted = false;
      for (int k = 0; k < i; k++) counted |= s_synth.v[k].notes && !s_synth.v[k].dying && s_synth.v[k].group == v->group;
      others += !counted;
      if (!oldest || v->group < oldest) oldest = v->group;
    }
    if (others <= keep) break;
    synth_hush(&s_synth, oldest);
  }
  int gain = 211;
  for (; vol < top; vol++) gain = gain * 983 / 1024; // the speaker's own scale, 0.36 dB a step
  s_group++;
  for (int i = 0; i < n; i++) synth_play(&s_synth, s_group, &t[i], gain);
  player_poll();
}

void player_stop(void) {
  if (!s_open) return;
  synth_hush(&s_synth, 0);
  make(2);                      // the end of the fade, in case the game now goes to load something
}

void player_end(void) {
  if (s_open) speaker_stop();
  closed();
}
#endif
