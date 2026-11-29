#!/usr/bin/env python3
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check and preview the arcboard piezo songs in piezo_songs.h without building or flashing.

For each song it checks the melody (master half) and harmony (slave half) against the rules in songs.md,
prints a timeline with the interval between the halves at every change, and renders a stereo square-wave
preview (melody left, harmony right) to .build/piezo/<SONG>.wav.

  song_tool.py                  check + render the current startup chime (PIEZO_STARTUP_CHIME)
  song_tool.py --play           ...and play it (macOS afplay)
  song_tool.py --song NAME      check + render another song from the library
  song_tool.py --all            check + render every song
  song_tool.py --list           list the songs in the library

Exits non-zero if any song breaks a rule.
"""

import argparse
import array
import math
import re
import shutil
import subprocess
import sys
import wave
from pathlib import Path

HERE = Path(__file__).resolve().parent
SONGS_H = HERE / "piezo_songs.h"
INTERVALS = ["unison", "m2", "M2", "m3", "M3", "P4", "tritone", "P5", "m6", "M6", "m7", "M7"]
DISSONANT = {"m2", "M2", "tritone", "m7", "M7"}
SAMPLE_RATE = 44100


def find_qmk_root():
    for parent in HERE.parents:
        if (parent / "quantum/audio/musical_notes.h").is_file():
            return parent
    sys.exit("can't find quantum/audio/musical_notes.h above " + str(HERE))


def read_defines(path):
    """#define lines with comments stripped and backslash continuations joined."""
    text = re.sub(r"/\*.*?\*/", "", path.read_text(), flags=re.S)
    text = re.sub(r"//[^\n]*", "", text).replace("\\\n", " ")
    return re.findall(r"^\s*#\s*define\s+(\w+(?:\([^)]*\))?)[ \t]*(.*)$", text, flags=re.M)


def load_qmk_notation(notes_h):
    """note frequencies, duration macros (in qmk duration units) and the default tempo, straight from qmk."""
    freqs, aliases, long_durations, short_to_long, tempo = {}, {}, {}, {}, 120
    for name, value in read_defines(notes_h):
        value = value.strip()
        if m := re.fullmatch(r"NOTE_(\w+)", name):
            if v := re.fullmatch(r"([\d.]+)f?", value):
                freqs[m.group(1)] = float(v.group(1))
            elif a := re.fullmatch(r"NOTE_(\w+)", value):
                aliases[m.group(1)] = a.group(1)
        elif m := re.fullmatch(r"(\w+_NOTE)\(note\)", name):
            if d := re.fullmatch(r"MUSICAL_NOTE\(note,\s*([\d +]+)\)", value):
                long_durations[m.group(1)] = sum(int(x) for x in d.group(1).split("+"))
        elif m := re.fullmatch(r"(\w\w_NOTE|\w__NOTE)\(n\)", name):
            if d := re.fullmatch(r"(\w+_NOTE)\(n\)", value):
                short_to_long[m.group(1)] = d.group(1)
        elif name == "TEMPO_DEFAULT" and value.isdigit():
            tempo = int(value)
    for alias, target in aliases.items():
        while target in aliases:
            target = aliases[target]
        if target in freqs:
            freqs[alias] = freqs[target]
    durations = {short: long_durations[long] for short, long in short_to_long.items() if long in long_durations}
    durations.update(long_durations)
    return freqs, durations, tempo


def load_library():
    melodies, harmonies, selected = {}, {}, None
    for name, value in read_defines(SONGS_H):
        if name == "PIEZO_STARTUP_CHIME":
            selected = value.strip()
        elif m := re.fullmatch(r"(\w+)_(MELODY|HARMONY)", name):
            (melodies if m.group(2) == "MELODY" else harmonies)[m.group(1)] = value
    return melodies, harmonies, selected


def display_name(note):
    """CS6 -> C#6, DF4 -> Db4"""
    if note == "REST":
        return "rest"
    if note[1:2] in ("S", "F") and note[2:].isdigit():
        return note[0] + ("#" if note[1] == "S" else "b") + note[2:]
    return note


def parse_voice(text, freqs, durations, errors, label):
    """'E__NOTE(_A6), M__NOTE(_REST, 6), ...' -> [(freq, units, 'A6')]"""
    notes, used = [], []
    for m in re.finditer(r"(\w+)\(\s*_(\w+)\s*(?:,\s*(\d+)\s*)?\)", text):
        used.append(m.span())
        macro, note, custom = m.groups()
        if macro in ("M__NOTE", "MUSICAL_NOTE") and custom:
            units = int(custom)
        elif macro in durations and not custom:
            units = durations[macro]
        else:
            errors.append(f"{label}: unknown duration macro {m.group(0)}")
            continue
        if note not in freqs:
            errors.append(f"{label}: unknown note _{note} in {m.group(0)}")
            continue
        notes.append((freqs[note], units, display_name(note)))
    leftover = text
    for start, end in reversed(used):
        leftover = leftover[:start] + leftover[end:]
    if leftover.strip(" \t,"):
        errors.append(f"{label}: couldn't parse '{leftover.strip(' ,')}'")
    if not notes:
        errors.append(f"{label}: no notes")
    return notes


def schedule(notes, tempo, errors, warnings, label):
    """note on/off times in ms, the way quantum/audio/audio.c plays them, incl. the rest it slips between repeats."""
    to_ms = lambda units: units * 1875 // (tempo * 2)  # audio_duration_to_ms()
    events, t = [], 0
    for i, (freq, units, name) in enumerate(notes):
        if i and freq == notes[i - 1][0]:
            what = "two rests" if freq == 0 else f"{name} twice"
            errors.append(f"{label}: note {i + 1} repeats the previous one ({what}); the core slips a "
                          f"{to_ms(2)}ms rest in and this half falls behind. see songs.md 'repeated notes'")
            events.append((t, 0.0, "rest"))
            t += to_ms(2)
        events.append((t, freq, name))
        t += to_ms(units)
    if notes and notes[0][0] != 0:
        warnings.append(f"{label}: doesn't start with S__NOTE(_REST); the amp may clip the first note")
    return events, t


def interval(mel, har):
    semis = round(12 * math.log2(mel / har))
    name = INTERVALS[abs(semis) % 12]
    octaves = abs(semis) // 12
    text = name + (f" +{octaves}oct" if octaves else "") + (" (harmony above)" if semis < 0 else "")
    return text + ("  <- dissonant" if name in DISSONANT else "")


def sounding(events, end, t):
    for i, (start, freq, name) in enumerate(events):
        stop = events[i + 1][0] if i + 1 < len(events) else end
        if start <= t < stop:
            return freq, name
    return 0.0, "-"


def render(events, end):
    """50% square wave, like the dac_basic driver."""
    out = array.array("h", bytes(2 * (end * SAMPLE_RATE // 1000)))
    for i, (start, freq, _) in enumerate(events):
        if not freq:
            continue
        stop = events[i + 1][0] if i + 1 < len(events) else end
        first, last = start * SAMPLE_RATE // 1000, stop * SAMPLE_RATE // 1000
        for n in range(first, last):
            out[n] = 8000 if ((n - first) * freq / SAMPLE_RATE) % 1 < 0.5 else -8000
    return out


def check_song(name, melodies, harmonies, freqs, durations, tempo, out_dir, play):
    errors, warnings, notes = [], [], []
    if name not in melodies or name not in harmonies:
        missing = [v for v, lib in (("MELODY", melodies), ("HARMONY", harmonies)) if name not in lib]
        print(f"\n{name}: missing {' and '.join(name + '_' + v for v in missing)} in {SONGS_H.name}")
        return False
    mel_notes = parse_voice(melodies[name], freqs, durations, errors, "melody")
    har_notes = parse_voice(harmonies[name], freqs, durations, errors, "harmony")
    mel, mel_end = schedule(mel_notes, tempo, errors, warnings, "melody")
    har, har_end = schedule(har_notes, tempo, errors, warnings, "harmony")
    if sum(u for _, u, _ in mel_notes) != sum(u for _, u, _ in har_notes):
        warnings.append(f"the halves finish {abs(mel_end - har_end)}ms apart (melody {mel_end}ms, harmony {har_end}ms)")
    elif mel_end != har_end and not errors:
        notes.append(f"the halves end {abs(mel_end - har_end)}ms apart from per-note ms rounding (as in the firmware); inaudible")

    print(f"\n{name}  (tempo {tempo}: whole note = {64 * 1875 // (tempo * 2)}ms)")
    print(f"  melody (master): {len(mel_notes)} notes, {mel_end}ms   harmony (slave): {len(har_notes)} notes, {har_end}ms")
    print(f"  {'ms':>6}  {'melody':<8} {'harmony':<8} interval")
    end = max(mel_end, har_end)
    for t in sorted({e[0] for e in mel + har}):
        (mf, mn), (hf, hn) = sounding(mel, mel_end, t), sounding(har, har_end, t)
        print(f"  {t:>6}  {mn:<8} {hn:<8} {interval(mf, hf) if mf and hf else ''}")
    for n in notes:
        print("  note:", n)
    for w in warnings:
        print("  warning:", w)
    for e in errors:
        print("  ERROR:", e)

    if mel or har:
        out_dir.mkdir(parents=True, exist_ok=True)
        path = out_dir / f"{name}.wav"
        left, right = render(mel, end), render(har, end)
        stereo = array.array("h", [0]) * (2 * len(left))
        stereo[0::2], stereo[1::2] = left, right
        with wave.open(str(path), "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(SAMPLE_RATE)
            w.writeframes(stereo.tobytes())
        print(f"  preview (melody left, harmony right): {path}")
        if play:
            if shutil.which("afplay"):
                subprocess.run(["afplay", str(path)])
            else:
                print("  --play needs afplay (macOS); open the wav instead")
    return not errors


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--song", help="song NAME from piezo_songs.h (default: PIEZO_STARTUP_CHIME)")
    parser.add_argument("--all", action="store_true", help="check every song in the library")
    parser.add_argument("--list", action="store_true", help="list the songs in the library")
    parser.add_argument("--play", action="store_true", help="play the preview (macOS afplay)")
    parser.add_argument("--tempo", type=int, help="bpm (default: qmk's TEMPO_DEFAULT)")
    args = parser.parse_args()

    root = find_qmk_root()
    freqs, durations, tempo = load_qmk_notation(root / "quantum/audio/musical_notes.h")
    melodies, harmonies, selected = load_library()
    songs = sorted(set(melodies) | set(harmonies))

    if args.list:
        for s in songs:
            print(("* " if s == selected else "  ") + s)
        print("\n* = PIEZO_STARTUP_CHIME")
        return 0

    names = songs if args.all else [args.song or selected]
    if not names or names == [None]:
        sys.exit(f"no song selected; set PIEZO_STARTUP_CHIME in {SONGS_H.name} or pass --song")
    ok = all([check_song(n, melodies, harmonies, freqs, durations, args.tempo or tempo, root / ".build/piezo", args.play) for n in names])
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
