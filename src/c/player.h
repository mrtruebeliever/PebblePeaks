#pragma once
#include <pebble.h>

// Takes the place of speaker_play_notes() and speaker_play_tracks(). Those start and stop
// each note at full strength and switch the amplifier off after each sound, which can both be
// heard as a tick, and they refuse a sound as long as another one plays.
//
// Plays the tracks at `vol` (0-100). `top` is the loudest that this game plays anything at
// the present setting; use the same for all its sounds. `keep`: how many of the sounds that
// are heard now may go on, the others make room. The notes and samples must stay around, and with
// keep > 0 they must not change while they play.
void player_play(const SpeakerTrack *t, int n, int vol, int top, int keep);
static inline void player_notes(const SpeakerNote *notes, int count, int vol, int top, int keep) {
  SpeakerTrack t = {notes, count, NULL};
  player_play(&t, 1, vol, top, keep);
}
void player_stop(void);         // a quick fade
void player_poll(void);         // call it before and after drawing: it keeps the sound going
void player_end(void);          // the app closes
