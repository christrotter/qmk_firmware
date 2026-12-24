# piezo songs

Both halves have a piezo, and every song is a **duet**: the master half (the one with USB) plays the **melody** and the slave half plays the **harmony**.
They start together over the split link, so the chords come from the two halves sounding at once.

| file | what's in it |
|------|--------------|
| `piezo_songs.h` | the song library, and `PIEZO_STARTUP_CHIME`, which picks the song played on (re)connect |
| `song_tool.py`  | checks a song against the rules below and renders/plays a preview, no build or flash needed |
| `piezo.c`       | the playback/sync code (you shouldn't need to touch it to write songs) |

## quick start

1. Add a song to `piezo_songs.h` (or point `PIEZO_STARTUP_CHIME` at another one):
   ```c
   #define MY_SONG_MELODY  S__NOTE(_REST), E__NOTE(_E6), E__NOTE(_G6), H__NOTE(_C7)
   #define MY_SONG_HARMONY S__NOTE(_REST), E__NOTE(_C6), E__NOTE(_E6), H__NOTE(_G6)

   #define PIEZO_STARTUP_CHIME MY_SONG
   ```
2. Check it and listen (melody on the left channel, harmony on the right):
   ```sh
   python3 keyboards/handwired/arcboard_mk22/keymaps/christrotter/song_tool.py --play
   ```
3. Build, then **flash both halves**: the slave plays its own copy of the harmony, so it needs the new firmware too.
   ```sh
   keyboards/handwired/arcboard_mk22/build.sh build
   ```

## notation

A song voice is a comma-separated list of `DURATION(_NOTE)` entries (QMK's `quantum/audio/musical_notes.h`).

**Notes:** `_C0` to `_B8`, sharps with `S` (`_CS6` = C#6), flats with `F` (`_DF6` = Db6), and `_REST` for silence.
A4 is 440 Hz; every octave doubles. Everything used so far (A5 880 Hz to C#7 2217 Hz) sounds good on these piezos.

**Durations:** in QMK a whole note is **one beat**, so at the default 120 bpm a whole note is 500 ms.
ms = units × 1875 / (tempo × 2), rounded down, the same as the firmware.

| macro | units | ms @120 | | dotted | units | ms @120 |
|-------|------:|--------:|-|--------|------:|--------:|
| `B__NOTE` breve        | 128 | 1000 | | `BD_NOTE` | 192 | 1500 |
| `W__NOTE` whole        |  64 |  500 | | `WD_NOTE` |  96 |  750 |
| `H__NOTE` half         |  32 |  250 | | `HD_NOTE` |  48 |  375 |
| `Q__NOTE` quarter      |  16 |  125 | | `QD_NOTE` |  24 |  187 |
| `E__NOTE` eighth       |   8 |   62 | | `ED_NOTE` |  12 |   93 |
| `S__NOTE` sixteenth    |   4 |   31 | | `SD_NOTE` |   6 |   46 |
| `T__NOTE` thirty-second|   2 |   15 | | `TD_NOTE` |   3 |   23 |

`M__NOTE(_A6, 20)` takes any number of units.

**Tempo:** 120 bpm (`TEMPO_DEFAULT`). To change it for every song, `#define TEMPO_DEFAULT 100` in the keymap's `config.h`, and pass `--tempo 100` to `song_tool.py`.

## rules

`song_tool.py` checks all of these.

1. **One note at a time per voice.** Each half has one amp and plays a single tone. Chords happen across the halves.
2. **Never repeat a pitch back-to-back within a voice, and that includes two rests in a row.** Each half times its own voice, and the audio core slips a short rest (15 ms at 120 bpm) between repeated notes, so that half falls behind the other. *(error)* See [repeated notes](#repeated-notes).
3. **Start both voices with `S__NOTE(_REST)`.** The amp wakes from shutdown when a song starts, and this gives it ~31 ms before the first real note. *(warning)*
4. **Make both voices the same total length** (in units), or one half stops early. *(warning)* Each note's length is rounded down to whole ms, so a voice with more notes can end a ms or two earlier. The tool reports that as an inaudible *note*.
5. **Rhythms don't have to match.** Each half schedules its notes from the shared start, so the harmony can hold a long note while the melody moves.

### repeated notes

To play the same pitch twice, split the first note and put an explicit rest in its place, keeping the total the same:

```c
E__NOTE(_A6), E__NOTE(_A6)                            // breaks rule 2
M__NOTE(_A6, 6), M__NOTE(_REST, 2), E__NOTE(_A6)      // same 16 units, audible re-attack
```

For two rests in a row, merge them into one: `M__NOTE(_REST, 12)` instead of `E__NOTE(_REST), S__NOTE(_REST)`.

## writing harmony that sounds good on piezos

The piezos play square waves, which are buzzy, so interval choice matters more than on a piano.
The tool prints the interval between the halves at every change:

- **thirds and sixths** (`m3`, `M3`, `m6`, `M6`) are the sweet ones. Parallel thirds (both current songs) are the easy win.
- **fourths, fifths, octaves** (`P4`, `P5`, `+1oct`) sound open and hollow, fine for a start or a final "power chord".
- **seconds, sevenths, the tritone** are flagged `<- dissonant`. They buzz and beat, so use them as passing tension that resolves.
- Keep the melody on top. The tool marks `(harmony above)` where the voices cross.
- End on a chord tone. A leading tone (e.g. G# in A) stepping up to the tonic makes a satisfying finish.
- Major sounds bright and "ready", minor more dramatic. `CHIME_A_MAJOR` and `CHIME_A_MINOR` are the same tune in both modes, for comparison.

## song_tool.py

```sh
T=keyboards/handwired/arcboard_mk22/keymaps/christrotter/song_tool.py
python3 $T                     # check + render the current startup chime
python3 $T --play              # ...and play it (macOS afplay)
python3 $T --song CHIME_A_MINOR
python3 $T --all               # check + render every song
python3 $T --list              # * marks PIEZO_STARTUP_CHIME
```

It reads `piezo_songs.h` and QMK's `musical_notes.h` directly, so note names, durations and timing match the firmware.
For each song it prints a timeline (`ms  melody  harmony  interval`) plus any warnings and errors, and writes `.build/piezo/<SONG>.wav` (gitignored).
It exits non-zero if a song breaks a rule.

## under the hood

- `piezo.c` builds `startup_melody` / `startup_harmony` from `PIEZO_STARTUP_CHIME` with the `PIEZO_VOICE()` macro in `piezo_songs.h`.
- QMK's own `STARTUP_SONG` is `NO_SOUND` (keymap `config.h`). It only plays at boot, and flashing just the master doesn't reboot the slave.
- Instead the master polls the slave every `PIEZO_LINK_POLL_MS` (250 ms) with the `RPC_ID_USER_PIEZO_SYNC` split transaction. If either half has booted (or the master saw the link drop) since they last chimed, the slave starts the harmony in the RPC handler and replies, and the master starts the melody. They start less than 1 ms apart.
- The input test's success sounds (`INPUT_OK_HALF`, `INPUT_OK_ALL`, `input_test_sound` in `piezo.c`) are the exception: the slave plays them itself when the master's input test map tells it to (`input_test.c`), the short one alone on the half that finished, the long one as a duet started by the map's last message.
- `PLAY_SONG(...)` anywhere else in the keymap only sounds on the **master** (the slave doesn't run keymap logic).
  To play a duet at other times (e.g. a layer jingle), extend the sync RPC to carry a song id and have `piezo_sync_handler()` pick the harmony.
- Volume: lower `AUDIO_DAC_SAMPLE_MAX` (default `4095U`). Pins and amp details are in the keyboard `readme.md` audio section.
