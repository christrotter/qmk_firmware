// Copyright 2026 Chris Trotter (@christrotter)
// SPDX-License-Identifier: GPL-2.0-or-later

// piezo song library. how-to + rules: songs.md; check/preview without flashing: song_tool.py
//
// every song is a pair of note lists: <NAME>_MELODY (master half) and <NAME>_HARMONY (slave half).
// - one note at a time per voice (each half has one speaker)
// - never repeat a pitch back-to-back within a voice, rests included; the audio core slips a short rest in, which
//   pushes that half out of step with the other
// - start both voices with S__NOTE(_REST) so the amp can come out of shutdown before the first note

#pragma once

// the song both halves chime on (re)connect; set it to any <NAME> below
#define PIEZO_STARTUP_CHIME CHIME_A_MAJOR

// a rising a-major line in parallel thirds (I, IV, V, I), with the harmony's g# leading tone resolving up to the tonic
#define CHIME_A_MAJOR_MELODY  S__NOTE(_REST), E__NOTE(_CS6), E__NOTE(_E6),  E__NOTE(_FS6), E__NOTE(_A6),  Q__NOTE(_GS6), Q__NOTE(_B6),  W__NOTE(_CS7)
#define CHIME_A_MAJOR_HARMONY S__NOTE(_REST), E__NOTE(_A5),  E__NOTE(_CS6), E__NOTE(_D6),  E__NOTE(_FS6), Q__NOTE(_E6),  Q__NOTE(_GS6), W__NOTE(_A6)

// the same shape in a minor (i, iv, V, i), with the g# leading tone resolving up to the tonic in both voices
#define CHIME_A_MINOR_MELODY  S__NOTE(_REST), E__NOTE(_C6),  E__NOTE(_E6),  E__NOTE(_F6),  E__NOTE(_A6),  Q__NOTE(_GS6), Q__NOTE(_B6),  W__NOTE(_C7)
#define CHIME_A_MINOR_HARMONY S__NOTE(_REST), E__NOTE(_A5),  E__NOTE(_C6),  E__NOTE(_D6),  E__NOTE(_F6),  Q__NOTE(_E6),  Q__NOTE(_GS6), W__NOTE(_A6)

// the input test's success sounds (input-test.md): an upward trill in a major, c# d, e f#, g# a, settling on the tonic.
// one half's inputs all registered: the short one (~560 ms), played alone on that half, so both voices are the melody
#define INPUT_OK_HALF_MELODY  S__NOTE(_REST), S__NOTE(_CS6), S__NOTE(_D6), S__NOTE(_CS6), S__NOTE(_D6), S__NOTE(_E6), S__NOTE(_FS6), S__NOTE(_E6), S__NOTE(_FS6), S__NOTE(_GS6), S__NOTE(_A6), S__NOTE(_GS6), QD_NOTE(_A6)
#define INPUT_OK_HALF_HARMONY S__NOTE(_REST), S__NOTE(_CS6), S__NOTE(_D6), S__NOTE(_CS6), S__NOTE(_D6), S__NOTE(_E6), S__NOTE(_FS6), S__NOTE(_E6), S__NOTE(_FS6), S__NOTE(_GS6), S__NOTE(_A6), S__NOTE(_GS6), QD_NOTE(_A6)
// both halves': twice as long, a duet in parallel thirds below, ending on a6 over c#6
#define INPUT_OK_ALL_MELODY  S__NOTE(_REST), E__NOTE(_CS6), E__NOTE(_D6), E__NOTE(_CS6), E__NOTE(_D6), E__NOTE(_E6),  E__NOTE(_FS6), E__NOTE(_E6),  E__NOTE(_FS6), E__NOTE(_GS6), E__NOTE(_A6),  E__NOTE(_GS6), M__NOTE(_A6, 52)
#define INPUT_OK_ALL_HARMONY S__NOTE(_REST), E__NOTE(_A5),  E__NOTE(_B5), E__NOTE(_A5),  E__NOTE(_B5), E__NOTE(_CS6), E__NOTE(_D6),  E__NOTE(_CS6), E__NOTE(_D6),  E__NOTE(_E6),  E__NOTE(_FS6), E__NOTE(_E6),  M__NOTE(_CS6, 52)

// PIEZO_VOICE(CHIME_A_MAJOR, MELODY) -> CHIME_A_MAJOR_MELODY; the extra level lets the song name be a macro itself
#define PIEZO_VOICE_(song, voice) song##_##voice
#define PIEZO_VOICE(song, voice) PIEZO_VOICE_(song, voice)
