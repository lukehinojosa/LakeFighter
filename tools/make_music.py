"""Builds the music into app/assets/music. Needs numpy, scipy and soundfile.

    python tools/make_music.py            build the music and print the balance report
    python tools/make_music.py main       build only the songs named
    python tools/make_music.py --check    only report on the music already built

Songs are written below as notes and chords, one string per bar. A note is NAME:LENGTH, with lengths in sixteenths
and "-" for a rest. The voices are those of an old handheld (two pulses, a soft triangle and noise) with some FM brass
to match the sound effects. Notes ringing past the end of a song wrap around to its start, so it loops cleanly.
"""
import sys
from fractions import Fraction
from pathlib import Path

import numpy as np
import soundfile
from scipy import signal

from make_sounds import RATE, band, bell, decay, fm, glide, lowpass, noise, sine, span, weigh

OUT_RATE = 32000
OUT_DIR = Path(__file__).resolve().parent.parent / "app" / "assets" / "music"
LOUDNESS = -24
CUTOFF = 6200

LETTERS = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
QUALITIES = {"": (0, 4, 7), "m": (0, 3, 7)}

# Each part: how the bars are played, how far it is transposed, then (chord, melody) for each bar
HOOK = [
    ("C", "C5:3 C5:3 G5:4 A5:2 G5:2 E5:2"),
    ("Bb", "Bb4:3 Bb4:3 F5:4 G5:2 F5:2 D5:2"),
    ("Ab", "C5:3 C5:3 Ab5:4 Bb5:2 Ab5:2 G5:2"),
    ("G", "G5:8 D5:4/3 E5:4/3 F5:4/3 G5:4"),
]

TRIUMPH = HOOK + [
    ("Am", "A5:3 A5:3 C6:4 D6:2 C6:2 A5:2"),
    ("F", "F5:3 F5:3 C6:4 A5:2 G5:2 A5:2"),
    ("G", "B5:3 B5:3 D6:4 C6:2 B5:2 G5:2"),
    ("C", "C6:3 C6:3 C6:10"),
]

MAIN = [
    ("grand", 0, [
        ("C", "C5:2 -:2 C5:4/3 C5:4/3 C5:4/3 C5:6 -:2"),
        ("C", "C5:2 -:2 C5:4/3 C5:4/3 C5:4/3 G5:8"),
        ("Ab", "C5:2 -:2 C5:4/3 C5:4/3 C5:4/3 Eb5:4 Ab5:4"),
        ("Bb", "D5:2 -:2 D5:4/3 D5:4/3 D5:4/3 F5:4 Bb5:4"),
    ]),
    ("grand_rise", 0, [
        ("C", "C6:8 G5:3 E5:1 G5:4"),
        ("Ab", "Ab5:3 G5:1 Ab5:8 C6:4"),
        ("Bb", "Bb5:4 F5:4/3 Bb5:4/3 D6:4/3 D6:8"),
        ("G", "D6:4 B5:4 G5:4 G4:4/3 A4:4/3 B4:4/3"),
    ]),
    ("march", 0, HOOK + [
        ("C", "C5:3 C5:3 G5:4 A5:2 G5:2 E5:2"),
        ("Bb", "Bb4:3 Bb4:3 F5:4 G5:2 F5:2 D5:2"),
        ("Ab", "Ab5:3 G5:1 Ab5:4 Bb5:3 Ab5:1 Bb5:4"),
        ("C", "C6:6 G5:2 C6:8"),
    ]),
    ("march_full", 0, TRIUMPH),
    ("lake", 0, [
        ("Am", "E5:6 D5:2 C5:4 A4:4"),
        ("F", "A4:4 C5:4 F5:6 E5:2"),
        ("C", "E5:6 D5:2 C5:2 D5:2 E5:4"),
        ("G", "D5:12 G4:4"),
    ]),
    ("lake_rise", 0, [
        ("Am", "C5:6 B4:2 A4:4 E5:4"),
        ("F", "F5:6 E5:2 D5:2 C5:2 A4:4"),
        ("Dm", "D5:4 F5:4 A5:4 G5:2 F5:2"),
        ("G", "G5:8 A5:4 B5:4"),
    ]),
    ("charge", 0, [
        ("Cm", "C5:3 C5:3 G5:4 Ab5:2 G5:2 Eb5:2"),
        ("Ab", "Ab4:4/3 Ab4:4/3 Ab4:4/3 C5:4 Eb5:6 C5:2"),
        ("Cm", "C5:3 C5:3 G5:4 Bb5:2 Ab5:2 G5:2"),
        ("Bb", "Bb4:4/3 Bb4:4/3 Bb4:4/3 D5:4 F5:6 D5:2"),
        ("Ab", "C5:4/3 C5:4/3 C5:4/3 Eb5:4 Ab5:6 Eb5:2"),
        ("Bb", "D5:4/3 D5:4/3 D5:4/3 F5:4 Bb5:6 F5:2"),
        ("F", "A5:3 F5:1 A5:4 C6:8"),
        ("A", "A5:4/3 A5:4/3 A5:4/3 C#6:4 E5:4 A5:4"),
    ]),
    ("march_full", 2, TRIUMPH), # Up a step for the last time through
    ("charge", 0, [
        ("Bb", "Bb4:3 Bb4:3 F5:4 G5:2 F5:2 D5:2"),
        ("C", "C5:3 C5:3 G5:4 A5:2 G5:2 E5:2"),
        ("Ab", "Ab5:3 Ab5:3 C6:4 Bb5:2 Ab5:2 Eb5:2"),
        ("G", "G5:4/3 G5:4/3 G5:4/3 G5:4 D5:4 G4:4"),
    ]),
]

# The hook climbing a step at a time, ending on a beat of silence
CLIMB = [
    ("F", "F4:3 F4:3 C5:4 D5:2 C5:2 A4:2"),
    ("G", "G4:3 G4:3 D5:4 E5:2 D5:2 B4:2"),
    ("Ab", "Ab4:3 Ab4:3 Eb5:4 F5:2 Eb5:2 Ab5:2"),
    ("Bb", "Bb4:2 D5:2 F5:2 Bb5:2 D6:4 -:4"),
]

ANTHEM = [
    ("C", "G5:6 E5:2 C6:8"),
    ("G", "B5:6 A5:2 G5:8"),
    ("Am", "A5:6 B5:2 C6:4 A5:4"),
    ("F", "A5:6 G5:2 F5:4 A5:4"),
    ("C", "G5:6 E5:2 C6:8"),
    ("G", "D6:6 C6:2 B5:8"),
]

VICTORY = [
    ("dawn", 0, [
        ("Cm", "C4:3 C4:3 G4:10"),
        ("Cm", "-:16"),
        ("Ab", "C4:3 C4:3 Ab4:10"),
        ("Bb", "-:8 Bb4:4 D5:4"),
    ]),
    ("gather", 0, [
        ("Cm", "C5:3 C5:3 G5:10"),
        ("Ab", "C5:3 C5:3 Ab5:10"),
        ("Fm", "F5:3 F5:3 Ab5:4 G5:2 F5:2 Eb5:2"),
        ("G", "D5:8 B4:4 G4:4"),
    ]),
    ("climb", 0, CLIMB),
    ("glory", 0, [
        ("C", "C5:6 C5:6 G5:4"),
        ("C", "G5:4 A5:4 G5:4 E5:4"),
        ("Bb", "Bb4:6 Bb4:6 F5:4"),
        ("Bb", "F5:4 G5:4 F5:4 D5:4"),
        ("Ab", "C5:6 C5:6 Ab5:4"),
        ("Ab", "Ab5:4 Bb5:4 Ab5:4 C6:4"),
        ("Bb", "D6:8 Bb5:4 F5:4"),
        ("G", "G5:4 B5:4 D6:4 G4:4/3 A4:4/3 B4:4/3"),
    ]),
    ("hook", 0, TRIUMPH),
    ("anthem", 0, ANTHEM + [
        ("F", "C6:4 A5:4 C6:4 A5:4"),
        ("G", "B5:6 C6:2 D6:8"),
    ]),
    ("lake", 0, [
        ("Am", "E5:6 D5:2 C5:4 A4:4"),
        ("F", "A4:4 C5:4 F5:6 E5:2"),
        ("C", "E5:6 D5:2 C5:2 D5:2 E5:4"),
        ("G", "D5:12 G4:4"),
    ]),
    ("gather", 0, [
        ("Am", "C5:6 B4:2 A4:4 E5:4"),
        ("F", "F5:6 E5:2 D5:2 C5:2 A4:4"),
        ("Dm", "D5:4 F5:4 A5:4 G5:2 F5:2"),
        ("G", "G5:8 F5:4 D5:4"),
    ]),
    ("climb", 0, CLIMB),
    ("storm", 0, MAIN[6][2]),
    ("hook", 2, TRIUMPH), # Up a step from here to the end
    ("anthem", 2, ANTHEM + [
        ("Bb", "D6:8 Bb5:8"),
        ("C", "C6:12 -:4"),
    ]),
    ("away", 0, [
        ("Bb", "Bb4:3 Bb4:3 F5:4 G5:2 F5:2 D5:2"),
        ("Ab", "Ab4:3 Ab4:3 Eb5:4 F5:2 Eb5:2 C5:2"),
        ("Fm", "F5:8 Ab5:8"),
        ("G", "G5:12 -:4"),
    ]),
]

# Tempo, parts, and how much of the sound of a concert hall to add
SONGS = {"main": (164, MAIN, 0.0), "victory": (168, VICTORY, 0.3)}

GALLOP = [(at, 1.5 if at % 4 == 0 else 0.8, 12 if at in (6, 14) else 0) for at in (0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15)]
PUSH = [(0, 2.6, 0), (3, 2.6, 0), (6, 1.5, 12), (8, 1.5, 0), (10, 1.5, 12), (12, 1.5, 7), (14, 1.5, 12)]
STABS = [(0, 1.5), (4, 1), (5.33, 1), (6.67, 1), (8, 6)]

# Bass steps are (sixteenth, length, semitones over the root), and horns are (sixteenth, length) for the whole chord.
# Choir holds the chord, counter plays the hook low under another tune, bells ring the bar in, and ramp is how the
# volume grows over the part. A part ends with a drum roll unless fill is False.
# Drums are K kick, S snare, s soft snare, h hat, T big drum, B big drum with a snare. Each bar takes the next pattern.
STYLES = {
    "grand": {"lead": 0.25, "level": 1.0, "harmony": True, "second": "none", "brass": 1.0, "horns": STABS,
              "bass": [(0, 2, 0), (4, 1.2, 0), (5.33, 1.2, 0), (6.67, 1.2, 0), (8, 7, 0)],
              "drums": ["B...........T.T.", "B.......B...ssSS"]},
    "grand_rise": {"lead": 0.25, "level": 1.0, "harmony": True, "second": "run", "brass": 1.0, "horns": [(0, 7), (8, 7)],
                   "bass": GALLOP, "drums": ["B.ssS.ssT.ssS.ss", "B.ssS.ssT.ssSSSS"]},
    "march": {"lead": 0.25, "level": 1.0, "harmony": False, "second": "run", "brass": 0.5, "horns": [(0, 2), (3, 2), (6, 3)],
              "bass": PUSH, "drums": ["K.hKS.ssK.KsS.hs"]},
    "march_full": {"lead": 0.25, "level": 1.0, "harmony": True, "second": "run", "brass": 1.0, "horns": [(0, 2.6), (3, 2.6), (6, 9)],
                   "bass": GALLOP, "drums": ["K.sKS.ssK.KsS.ss", "K.sKS.ssK.KsS.SS"]},
    "lake": {"lead": 0.5, "level": 0.8, "harmony": False, "second": "ripple", "brass": 0.0, "horns": [],
             "bass": [(0, 5.5, 0), (6, 1.5, 7), (8, 5.5, 12), (14, 1.5, 7)], "drums": ["K.h.h.h.s.h.h.h."]},
    "lake_rise": {"lead": 0.5, "level": 0.95, "harmony": True, "second": "ripple", "brass": 0.5, "horns": [(0, 15)],
                  "bass": [(at, 1.5, 0) for at in range(0, 16, 2)], "drums": ["K.s.K.s.K.s.K.ss"]},
    "charge": {"lead": 0.25, "level": 1.0, "harmony": True, "second": "none", "brass": 0.9, "horns": [(0, 2), (6, 2), (8, 2), (12, 3)],
               "bass": GALLOP, "drums": ["K.ssS.ssK.ssS.ss", "K.ssS.ssT.T.S.SS"]},
    "dawn": {"lead": 0.5, "level": 0.35, "harmony": False, "second": "none", "brass": 0.8, "horns": [], "choir": 0.6, "bells": True,
             "bass": [(0, 15, 0)], "drums": ["T..T............", "T..T........T.T."], "ramp": (0.4, 0.6), "fill": False, "crash": False},
    "gather": {"lead": 0.5, "level": 0.7, "harmony": True, "second": "ripple", "brass": 0.8, "horns": [], "choir": 0.8,
               "bass": [(at, 1.5, 0) for at in range(0, 16, 2)], "drums": ["T.s.s.s.T.s.s.ss"], "ramp": (0.55, 0.75), "fill": False, "crash": False},
    "climb": {"lead": 0.25, "level": 1.0, "harmony": True, "second": "none", "brass": 1.0, "horns": [(0, 2.6), (3, 2.6), (6, 6)], "choir": 1.0,
              "bass": [(at, 0.8, 0) for at in range(12)], "drums": ["T...T...T...T...", "T.s.T.s.T.s.T.s.", "TsssTsssSsssSSSS", "BSSSTSSSTSSS...."],
              "ramp": (0.6, 1.05), "fill": False, "crash": False, "riser": True},
    "glory": {"lead": 0.25, "level": 1.1, "harmony": True, "second": "run", "brass": 1.2, "horns": STABS, "choir": 0.9, "bells": True,
              "bass": GALLOP, "drums": ["B...S.ssB.T.S.ss", "B...S.ssT.T.S.SS"], "ramp": (1.1, 1.1), "crash_every": 2},
    "anthem": {"lead": 0.25, "level": 1.15, "harmony": True, "second": "run", "brass": 1.0, "horns": [(0, 7.5), (8, 7.5)], "choir": 0.9, "counter": True, "bells": True,
               "bass": GALLOP, "drums": ["B.sKS.ssK.KsS.ss", "K.sKS.ssK.KsS.SS"], "ramp": (1.08, 1.15), "crash_every": 2},
    "away": {"lead": 0.5, "level": 0.9, "harmony": True, "second": "none", "brass": 1.0, "horns": [(0, 7), (8, 7)], "choir": 1.0,
             "bass": [(0, 7, 0), (8, 7, 0)], "drums": ["B.......T.......", "T.......T......."], "ramp": (1.0, 0.55), "fill": False},
}

# Bigger versions of two parts, for the victory song
STYLES["hook"] = STYLES["march_full"] | {"choir": 0.7, "bells": True, "ramp": (1.25, 1.35), "drums": ["B.sKS.ssK.KsS.ss", "K.sKS.ssK.KsS.SS"]}
STYLES["storm"] = STYLES["charge"] | {"choir": 0.8, "ramp": (1.1, 1.35)}


def frequency(pitch):
    return 440.0 * 2 ** ((pitch - 69) / 12)


def pitch_of(name):
    shift = 1 if "#" in name else -1 if "b" in name else 0
    return 12 * (int(name[-1]) + 1) + LETTERS[name[0]] + shift


def chord_of(name):
    """The root, as steps above C, and the three notes over it."""
    quality = "m" if name.endswith("m") else ""
    root = LETTERS[name[0]] + (-1 if "b" in name else 0)
    return root, QUALITIES[quality]


def shift_chord(name, shift):
    root, shape = chord_of(name)
    return root + shift, shape


def chord_pitches(chord, low, high):
    root, shape = chord
    tones = {(root + step) % 12 for step in shape}
    return [p for p in range(low, high) if p % 12 in tones]


def read_bar(text):
    """Notes as (start, length, pitch or None), checking that they fill the bar."""
    notes, at = [], Fraction(0)
    for word in text.split():
        name, length = word.split(":")
        notes.append((float(at), float(Fraction(length)), None if name == "-" else pitch_of(name)))
        at += Fraction(length)
    assert at == 16, (text, at)
    return notes


def envelope(t, seconds, hold, release=0.04):
    """A quick start, a fall to the held level in the coarse steps of an old sound chip, and a short release."""
    fall = hold + (1 - hold) * np.exp(-t / 0.12)
    fall = np.round(fall * 15) / 15
    smooth = signal.lfilter([0.02], [1, -0.98], fall, zi=[0.98])[0]
    return smooth * np.minimum(t / 0.004, 1) * np.clip((seconds + release - t) / release, 0, 1)


def pulse_note(pitch, seconds, duty, hold=0.55, vibrato=True):
    """A pulse wave built from its harmonics, so high notes stay clean."""
    t = span(seconds + 0.04)
    bend = 0.005 * np.sin(2 * np.pi * 5.5 * t) * np.clip((t - 0.22) / 0.2, 0, 1) if vibrato else 0.0
    base = frequency(pitch)
    phase = 2 * np.pi * np.cumsum(base * (1 + bend) * np.ones_like(t)) / RATE
    out = np.zeros_like(t)
    for n in range(1, int(7000 / base) + 1):
        out += 2 / (n * np.pi) * np.sin(n * np.pi * duty) * np.cos(n * phase)
    return out * envelope(t, seconds, hold)


def bass_note(pitch, seconds):
    t = span(seconds + 0.04)
    phase = frequency(pitch) * t
    wave = 4 * np.abs(phase % 1 - 0.5) - 1
    wave = 0.65 * wave + 0.25 * np.sin(4 * np.pi * phase) + 0.15 * np.sin(6 * np.pi * phase) # The overtone keeps it audible on small speakers
    return np.round(wave * 15) / 15 * envelope(t, seconds, 0.7)


def horn(pitch, seconds):
    """Bold FM brass: it opens up as it starts, with two copies slightly out of tune for width."""
    t = span(seconds + 0.06)
    shape = np.minimum(t / 0.015, 1) * np.clip((seconds + 0.06 - t) / 0.06, 0, 1) * (0.65 + 0.35 * np.exp(-t / 0.2))
    bright = shape * (1.3 + 1.2 * np.exp(-t / 0.09))
    base = frequency(pitch)
    return 0.5 * shape * (fm(base * 1.002, t, 1.0, bright) + fm(base * 0.998, t, 1.0, bright))


def choir(pitch, seconds):
    """Singers on an open vowel: three voices a little apart, swelling in."""
    t = span(seconds + 0.25)
    shape = np.clip(t / 0.12, 0, 1) * np.clip((seconds + 0.25 - t) / 0.25, 0, 1)
    out = np.zeros_like(t)
    for voice, tuning in enumerate((-0.12, 0.0, 0.11)):
        base = frequency(pitch + tuning)
        phase = 2 * np.pi * (base * t + 0.004 * base / 5 * np.sin(2 * np.pi * (4.6 + 0.4 * voice) * t)) + voice
        for n in range(1, int(3500 / base) + 1):
            vowel = sum(gain * np.exp(-((n * base - centre) / width) ** 2) for centre, width, gain in ((350, 350, 0.7), (750, 220, 1.0), (1150, 220, 0.7), (2700, 350, 0.25)))
            out += vowel / np.sqrt(n) * np.sin(n * phase)
    return out / 3 * shape


def drum(kind, seed):
    if kind == "K":
        t = span(0.2)
        return np.tanh(1.8 * sine(glide(t, 210, 50, 0.028), t) * decay(t, 0.065, 0.002))
    if kind == "T":
        t = span(0.8)
        skin = sine(glide(t, 130, 62, 0.05), t) * decay(t, 0.22, 0.002) + 0.4 * sine(glide(t, 190, 98, 0.05), t) * decay(t, 0.12, 0.002)
        return np.tanh(1.6 * skin + 0.5 * band(noise(t, seed), 300, 1500) * decay(t, 0.03, 0.002))
    if kind in "Ssr":
        t = span(0.22)
        level = {"S": 0.85, "s": 0.3, "r": 0.5}[kind]
        rattle = band(noise(t, seed), 900, 4200) * decay(t, 0.07 if kind == "S" else 0.03, 0.002) * 1.7
        return level * np.tanh(rattle + 0.7 * sine(glide(t, 260, 180, 0.02), t) * decay(t, 0.04, 0.002))
    if kind == "C":
        t = span(1.8)
        return 0.55 * band(noise(t, seed), 1800, 5500) * decay(t, 0.45, 0.002)
    if kind == "R":
        t = span(16 * 60 / 164 / 4)
        return 0.35 * band(noise(t, seed), 600, 3500) * (t / t[-1]) ** 2 * np.clip((t[-1] - t) / 0.01, 0, 1)
    t = span(0.06)
    return 0.3 * band(noise(t, seed), 2500, 5500) * decay(t, 0.016, 0.002)


class Song:
    def __init__(self, tempo, bars):
        self.step = 60 / tempo / 4
        self.length = int(round(bars * 16 * self.step * RATE))
        self.sides = np.zeros((2, self.length))
        self.volume = 1.0

    def add(self, at, part, level, pan=0.0):
        """Adds a part at a sixteenth, wrapping what runs past the end. Pan is -1 left to 1 right."""
        part = part * self.volume
        places = (int(at * self.step * RATE) + np.arange(len(part))) % self.length
        self.sides[0, places] += part * level * np.sqrt((1 - pan) / 2)
        self.sides[1, places] += part * level * np.sqrt((1 + pan) / 2)


def play_melody(song, at, notes, chord, style):
    for start, length, pitch in notes:
        if pitch is None:
            continue
        seconds = length * song.step * 0.92
        for tuning, pan in ((0.05, -0.35), (-0.05, 0.15)):
            song.add(at + start, pulse_note(pitch + tuning, seconds, style["lead"]), 0.27 * style["level"], pan)
        if style["harmony"]:
            under = [p for p in chord_pitches(chord, 48, 90) if 3 <= pitch - p <= 9]
            if under:
                song.add(at + start, pulse_note(under[-1], seconds, 0.25, 0.5), 0.24, 0.4)
        if style["brass"] > 0:
            song.add(at + start, horn(pitch, seconds), 0.24 * style["brass"], 0.1)
            song.add(at + start, horn(pitch - 12, seconds), 0.3 * style["brass"], -0.1)
        if style["second"] == "ripple":
            song.add(at + start + 3, pulse_note(pitch, seconds, 0.5, 0.4), 0.1, 0.55) # A quiet echo across the water


def play_horns(song, at, chord, style):
    tones = chord_pitches(chord, 50, 68)[:4]
    for start, length in style["horns"]:
        for i, pitch in enumerate(tones):
            song.add(at + start, horn(pitch, length * song.step * 0.9), 0.15, -0.5 + i / 3)


def play_second(song, at, chord, style):
    if style["second"] == "none":
        return
    run = style["second"] == "run"
    tones = chord_pitches(chord, 60 if run else 57, 84)
    order = [0, 1, 2, 3, 2, 1, 3, 2] if run else [0, 1, 2, 3, 4, 3, 2, 1]
    for start in range(16):
        pitch = tones[order[start % 8]]
        pan = 0.5 if run else 0.35 if start % 2 else -0.45
        song.add(at + start, pulse_note(pitch, song.step * 0.8, 0.125 if run else 0.25, 0.3, False), 0.13, pan)


def play_extras(song, at, chord, style, length):
    if style.get("choir"):
        for i, pitch in enumerate(chord_pitches(chord, 55, 74)[:5]):
            song.add(at, choir(pitch, length * song.step), 0.17 * style["choir"], -0.7 + 0.35 * i)
    root, shape = chord
    low = 48 + root % 12 - (12 if root % 12 > 8 else 0)
    if style.get("counter"):
        for start, length, over in ((0, 3, 0), (3, 3, 0), (6, 4, 7), (10, 2, 12), (12, 2, 7), (14, 2, shape[1])):
            song.add(at + start, horn(low + over, length * song.step * 0.9), 0.36, -0.3)
    if style.get("bells"):
        song.add(at, bell(frequency(low + 24), 2.4, 2.4, 1.6), 0.3, 0.45)


def play_drums(song, at, pattern, first, fill, big, seed):
    hits = [(i, kind, 1.0) for i, kind in enumerate(pattern) if kind != "."]
    if fill:
        # A roll that builds into the next part
        hits = [hit for hit in hits if hit[0] < 8]
        hits += [(8 + i / 2, "r", 0.5 + 0.7 * i / 15) for i in range(16)]
        hits.append((8, "K", 1.0))
        if big:
            hits.append((0, "R", 1.0))
    if first:
        hits.append((0, "C", 1.0))
    for start, kind, level in hits:
        if kind == "B":
            song.add(at + start, drum("T", seed), 0.65 * level)
            kind = "S"
        song.add(at + start, drum(kind, seed + int(start * 2) % 7), (0.45 if kind in "KT" else 0.62) * level, 0.12 if kind == "h" else 0.0)


def build(tempo, parts, hall):
    song = Song(tempo, sum(len(bars) for _, _, bars in parts))
    at = 0
    for name, shift, bars in parts:
        style = STYLES[name]
        assert all(len(pattern) == 16 for pattern in style["drums"]), name
        for index, (chord, melody) in enumerate(bars):
            notes = [(start, length, pitch and pitch + shift) for start, length, pitch in read_bar(melody)]
            chord = shift_chord(chord, shift)
            low, high = style.get("ramp", (1.0, 1.0))
            song.volume = low + (high - low) * index / max(1, len(bars) - 1)
            play_melody(song, at, notes, chord, style)
            play_horns(song, at, chord, style)
            play_second(song, at, chord, style)
            cut = style.get("riser") and index == len(bars) - 1
            play_extras(song, at, chord, style, 9 if cut else 15)
            root = 36 + chord[0] % 12
            root = root - 12 if root > 43 else root
            for start, length, over in style["bass"]:
                song.add(at + start, bass_note(root + over, length * song.step), 0.3)
            first = index == 0 or style["second"] == "none" and index % 2 == 0
            if "crash_every" in style:
                first = index % style["crash_every"] == 0
            first = first and style.get("crash", True)
            fill = index == len(bars) - 1 and style.get("fill", True)
            pattern = style["drums"][index % len(style["drums"])]
            play_drums(song, at, pattern, first, fill, name in ("grand_rise", "lake_rise"), at)
            if cut:
                song.add(at - 4, drum("R", at), 0.8)
            at += 16
    return finish(echo(song.sides, hall) if hall > 0 else song.sides)


def echo(sides, amount):
    """Puts the song in a large hall. The low end stays dry so it doesn't turn to mud."""
    t = span(2.2)
    out = []
    for seed, side in enumerate(sides):
        room = lowpass(noise(t, 900 + seed), 3000, 1) * np.exp(-t / 0.42) * np.clip((t - 0.02) / 0.02, 0, 1)
        room = signal.sosfilt(signal.butter(2, 250, "high", fs=RATE, output="sos"), room)
        room /= np.sqrt(np.sum(room ** 2))
        padded = np.concatenate([room, np.zeros(len(side) - len(room))])
        out.append(side + amount * np.fft.irfft(np.fft.rfft(side) * np.fft.rfft(padded), len(side)))
    return np.array(out)


def finish(sides):
    """The old sound chip's texture, smoothed. Worked on three times over so the filters join up at the loop."""
    out = []
    for side in sides:
        x = np.tile(side, 3)
        x = signal.sosfilt(signal.butter(2, 35, "high", fs=RATE, output="sos"), x)
        x = np.tanh(0.75 * x / np.percentile(np.abs(x), 99.5)) # Drives it a little, for punch
        small = np.round(signal.resample_poly(x, 1, 3) * 255) / 255
        x = lowpass(np.repeat(small, 3), CUTOFF, 4)
        frames = int(round(len(side) * OUT_RATE / RATE))
        x = signal.resample_poly(x, OUT_RATE, RATE)
        out.append(x[frames:2 * frames])
    out = np.array(out).T
    out *= 10 ** ((LOUDNESS - average(out, OUT_RATE)) / 20)
    return out


def average(x, rate):
    """Loudness over the whole song, in LUFS."""
    return -0.691 + 10 * np.log10(sum(np.mean(weigh(x[:, side], rate) ** 2) for side in range(2)))


def report(name, tempo, parts):
    """Prints how a song measures, and returns whether something is off."""
    x, rate = soundfile.read(OUT_DIR / (name + ".ogg"))
    mono = x.mean(axis=1)
    power = np.abs(np.fft.rfft(mono)) ** 2
    bins = np.fft.rfftfreq(len(mono), 1 / rate)
    share = lambda low, high: 100 * power[(bins >= low) & (bins < high)].sum() / power.sum()
    level, peak, harsh, sharp = average(x, rate), np.max(np.abs(x)), share(2500, 6000), share(6000, rate)
    jump = np.max(np.abs(x[0] - x[-1]))
    usual = np.percentile(np.abs(np.diff(x, axis=0)), 99.9)
    expected = int(round(round(sum(len(bars) for _, _, bars in parts) * 240 / tempo * RATE) * OUT_RATE / RATE))
    print(f"{name}: {len(x) / rate:.1f} s, loudness {level:.1f}, peak {peak:.2f}, harsh {harsh:.1f}%, sharp {sharp:.1f}%")
    print(f"  loop: {len(x) - expected} frames off, seam step {jump:.4f} (usual fastest {usual:.4f})")
    at = 0
    for style, _, bars in parts:
        size = int(len(bars) * 240 / tempo * rate)
        print(f"  {style:11s} {at / rate:5.1f} s  loudness {average(x[at:at + size], rate):.1f}")
        at += size
    return abs(level - LOUDNESS) > 1 or peak > 0.7 or harsh > 20 or sharp > 2 or jump > usual or len(x) != expected


def main():
    names = [name for name in sys.argv[1:] if name in SONGS] or list(SONGS)
    if "--check" not in sys.argv:
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        for name in names:
            x = build(*SONGS[name])
            with soundfile.SoundFile(OUT_DIR / (name + ".ogg"), "w", OUT_RATE, 2, format="OGG", subtype="VORBIS") as out:
                for start in range(0, len(x), OUT_RATE):
                    out.write(x[start:start + OUT_RATE])
    bad = [name for name in names if report(name, *SONGS[name][:2])]
    print("out of balance: " + ", ".join(bad) if bad else "all in balance")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
