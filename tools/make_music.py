"""Builds the music into app/assets/music. Needs numpy, scipy and soundfile.

    python tools/make_music.py            build the music and print the balance report
    python tools/make_music.py main       build only the songs named
    python tools/make_music.py --check    only report on the music already built

Songs are written below as notes and chords, one string per bar. A note is NAME:LENGTH, with lengths in sixteenths
"-" for a rest and @NUMBER for a pitch by number. The voices are those of an old handheld (two pulses, a soft triangle and noise) with some FM brass
to match the sound effects. Notes ringing past the end of a song wrap around to its start, so it loops cleanly.
"""
import json
import sys
from fractions import Fraction
from functools import cache
from pathlib import Path

import numpy as np
import soundfile
from scipy import signal

from make_sounds import RATE, band, bell, decay, fm, glide, lowpass, noise, sine, span, weigh

OUT_RATE = 32000
OUT_DIR = Path(__file__).resolve().parent.parent / "app" / "assets" / "music"
MARKERS = Path(__file__).resolve().parent / "markers" # Thumps placed with music_marker.py
THUMP_LEVEL = 0.34
LOUDNESS = -24
THUMP_ROOM = 10 # How much louder thumps may make a song
CUTOFF = 6200
HAT_LEVEL = 0.33
CRISP_CUTOFF = 14000
CRISP_LIFT = 1.0 # How much of the highs to add again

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

def tumble(top, groups):
    """Very fast notes falling in little groups of four, six groups to a bar."""
    return " ".join(f"@{top - 6 * group + step}:2/3" for group in range(groups) for step in (0, -1, -4, -5))


RIFF = [
    ("Am", "A4:2 A4:1 A4:1 C5:2 A4:2 Eb5:2 D5:2 C5:2 A4:2"),
    ("Am", "A4:2 A4:1 A4:1 C5:2 A4:2 E5:2 Eb5:2 D5:2 G4:2"),
    ("Bb", "Bb4:2 Bb4:1 Bb4:1 D5:2 Bb4:2 F5:2 E5:2 D5:2 Bb4:2"),
    ("E", "E5:2 D5:2 B4:2 G#4:2 E4:2 G#4:2 B4:2 D5:2"),
]

CLASH = [
    ("Am", "A5:3 E5:3 A5:2 B5:2 C6:4 B5:2"),
    ("Am", "A5:3 E5:3 C5:2 D5:2 E5:6"),
    ("F", "A5:3 F5:3 A5:2 C6:2 D6:4 C6:2"),
    ("G", "B5:3 G5:3 D5:2 E5:2 G5:6"),
    ("Am", "A5:3 E5:3 A5:2 B5:2 C6:4 B5:2"),
    ("Dm", "D6:3 A5:3 F5:2 A5:2 D6:4 C6:2"),
]

BATTLE = [
    ("plunge", 0, [
        ("Am", tumble(93, 6)),
        ("Bb", tumble(96, 6)),
    ]),
    ("slam", 0, [
        ("Am", "A4:1 A4:1 -:1 A4:1 A4:1 -:1 Eb5:2 " + tumble(84, 3)),
        ("E", "E5:1 E5:1 -:1 E5:1 E5:1 -:1 B5:2 " + tumble(88, 3)),
    ]),
    ("riff", 0, RIFF),
    ("clash", 0, CLASH + [
        ("Bb", "Bb5:3 F5:3 D5:2 F5:2 Bb5:4 D6:2"),
        ("E", "B5:4/3 B5:4/3 B5:4/3 B5:4 G#5:4 E5:4"),
    ]),
    ("clash_full", 0, CLASH + [
        ("F", "C6:3 C6:3 A5:2 F5:2 A5:2 C6:4"),
        ("G", "D6:3 D6:3 B5:2 G5:2 B5:2 D6:4"),
    ]),
    ("stalk", 0, [
        ("Am", "-:2 A4:2 C5:2 E5:2 Eb5:4 D5:2 C5:2"),
        ("Bb", "-:2 Bb4:2 D5:2 F5:2 E5:4 D5:2 Bb4:2"),
        ("C", "-:2 C5:2 E5:2 G5:2 F#5:4 E5:2 C5:2"),
        ("Dm", "-:2 D5:2 F5:2 A5:2 G#5:4 F5:2 D5:2"),
        ("F", "A5:2 -:2 A5:2 -:2 C6:2 A5:2 F5:4"),
        ("G", "B5:2 -:2 B5:2 -:2 D6:2 B5:2 G5:4"),
        ("E", "G#5:2 -:2 G#5:2 -:2 B5:2 G#5:2 E5:4"),
        ("E", "E5:2/3 F5:2/3 G#5:2/3 A5:2/3 B5:2/3 A5:2/3 G#5:2/3 F5:2/3 E5:2/3 F5:2/3 G#5:2/3 B5:2/3 D6:2/3 B5:2/3 G#5:2/3 E5:2/3 E5:2/3 F5:2/3 G#5:2/3 B5:2/3 D6:2/3 B5:2/3 G#5:2/3 E5:2/3"),
    ]),
    ("dark_hook", 0, [
        ("Am", "A4:3 A4:3 E5:4 F5:2 E5:2 C5:2"),
        ("G", "G4:3 G4:3 D5:4 E5:2 D5:2 B4:2"),
        ("F", "A4:3 A4:3 F5:4 G5:2 F5:2 E5:2"),
        ("E", "E5:8 B4:4/3 C5:4/3 D5:4/3 E5:4"),
        ("Am", "A5:3 A5:3 C6:4 D6:2 C6:2 A5:2"),
        ("F", "F5:3 F5:3 C6:4 A5:2 G5:2 A5:2"),
        ("Dm", "D5:3 D5:3 A5:4 Bb5:2 A5:2 F5:2"),
        ("E", "B5:3 B5:3 D6:4 C6:2 B5:2 G#5:2"),
    ]),
    ("riff", 0, RIFF),
    ("clash_full", 0, CLASH[:4] + [
        ("F", "F5:3 F5:3 C6:4 A5:2 F5:2 A5:2"),
        ("G", "G5:3 G5:3 D6:4 B5:2 G5:2 B5:2"),
        ("Bb", "Bb5:3 Bb5:3 D6:4 F6:2 D6:2 Bb5:2"),
        ("E", tumble(88, 6)),
    ]),
]

# Tempo, parts, how much of the sound of a concert hall to add, how many bars at the start play only once, and whether
# the highs are crisp instead of soft like an old sound chip's
SONGS = {"main": (164, MAIN, 0.0, 0, True), "victory": (168, VICTORY, 0.3, 0, True), "battle": (187.5, BATTLE, 0.0, 4, True)}

GALLOP = [(at, 1.5 if at % 4 == 0 else 0.8, 12 if at in (6, 14) else 0) for at in (0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15)]
PUSH = [(0, 2.6, 0), (3, 2.6, 0), (6, 1.5, 12), (8, 1.5, 0), (10, 1.5, 12), (12, 1.5, 7), (14, 1.5, 12)]
STABS = [(0, 1.5), (4, 1), (5.33, 1), (6.67, 1), (8, 6)]

# Bass steps are (sixteenth, length, semitones over the root), and horns are (sixteenth, length) for the whole chord.
# Choir holds the chord, counter plays the hook low under another tune, bells ring the bar in, toll does with a deep one, growl is like bass for the synth, and ramp is how the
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


DRIVE = [(at, 1.6, over) for at, over in zip(range(0, 16, 2), (0, 12, 0, 12, 0, 10, 7, 6))]
RUSH = ["K.hsS.hKK.hsS.hs", "K.hsS.hKK.KsS.SS"]

GROWL = [(0, 2.7, 0), (3, 2.7, 0), (6, 1.8, 12), (8, 0.9, 0), (9, 0.9, 0), (10, 1.8, 0), (12, 0.9, 0), (13, 0.9, 0), (14, 1.8, 12)]
GRIND = [(0, 2.7, 0), (3, 2.7, 0), (6, 1.8, 12), (8, 0.9, 0), (9, 0.9, 0), (10, 1.8, 10), (12, 1.8, 7), (14, 1.8, 6)]

# The battle's parts
STYLES |= {
    "plunge": {"lead": 0.25, "level": 1.2, "harmony": True, "second": "none", "brass": 0.4, "horns": [(at, 1.5) for at in range(0, 16, 2)], "choir": 1.2,
               "bass": [(at, 1.6, -at // 2) for at in range(0, 16, 2)], "drums": ["BsSsSsSsBsSsSsSs", "BsSsSsSsBSSSSSSS"], "ramp": (1.15, 1.25), "fill": False, "crash_every": 1},
    "slam": {"lead": 0.25, "level": 1.1, "harmony": True, "second": "none", "brass": 0.9, "horns": [(0, 0.9), (1, 0.9), (3, 0.9), (4, 0.9), (6, 1.8)], "choir": 1.2, "toll": True,
             "bass": [(0, 0.8, 0), (1, 0.8, 0), (3, 0.8, 0), (4, 0.8, 0), (6, 1.8, 6)] + [(at, 0.8, 12 - at) for at in range(8, 16)],
             "drums": ["BS.SS.B.SsSsSsSs", "BS.SS.B.SSSSSSSS"], "ramp": (1.3, 1.3), "fill": False, "crash_every": 1},
    "riff": {"growl": GROWL, "lead": 0.25, "level": 0.9, "harmony": False, "second": "none", "brass": 0.8, "horns": [(0, 1.5), (6, 1.5)],
             "bass": GALLOP, "drums": RUSH, "ramp": (1.2, 1.2), "crash_every": 4},
    "clash": {"growl": GRIND, "lead": 0.25, "level": 1.1, "harmony": False, "second": "run", "brass": 0.6, "horns": [(0, 2), (3, 2), (6, 2)],
              "bass": DRIVE, "drums": RUSH, "ramp": (1.3, 1.35), "crash_every": 4},
    "clash_full": {"growl": GRIND, "lead": 0.25, "level": 1.1, "harmony": True, "second": "run", "brass": 0.9, "horns": [(0, 2), (3, 2), (6, 2), (10, 2), (12, 3)],
                   "bass": DRIVE, "drums": RUSH, "ramp": (1.2, 1.3), "crash_every": 4},
    "stalk": {"growl": GROWL, "lead": 0.5, "level": 1.0, "harmony": True, "second": "none", "brass": 0.8, "horns": [(0, 1.5), (3, 1.5)], "choir": 1.0,
              "bass": GALLOP, "drums": ["K.ssS.ssK.KsS.ss", "K.ssS.ssT.T.S.SS"], "ramp": (0.95, 1.25), "crash_every": 4},
    "dark_hook": {"growl": GROWL, "lead": 0.25, "level": 1.1, "harmony": True, "second": "run", "brass": 1.0, "horns": [(0, 2.6), (3, 2.6), (6, 9)], "choir": 1.6, "toll": True,
                  "bass": GALLOP, "drums": ["B.sKS.ssK.KsS.ss", "K.sKS.ssK.KsS.SS"], "ramp": (1.15, 1.2), "crash_every": 4},
}

for name, _, _ in BATTLE:
    STYLES[name]["hats"] = True
for name in ("plunge", "slam"):
    STYLES[name]["growl"] = STYLES[name]["bass"]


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


def read_pitch(name):
    if name == "-":
        return None
    return int(name[1:]) if name[0] == "@" else pitch_of(name)


def read_bar(text):
    """Notes as (start, length, pitch or None), checking that they fill the bar."""
    notes, at = [], Fraction(0)
    for word in text.split():
        name, length = word.split(":")
        notes.append((float(at), float(Fraction(length)), read_pitch(name)))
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
    for n in range(1, int(13000 / base) + 1):
        out += 2 / (n * np.pi) * np.sin(n * np.pi * duty) * np.cos(n * phase)
    return out * envelope(t, seconds, hold)


def bass_note(pitch, seconds):
    t = span(seconds + 0.04)
    phase = frequency(pitch) * t
    wave = 4 * np.abs(phase % 1 - 0.5) - 1
    wave = 0.65 * wave + 0.25 * np.sin(4 * np.pi * phase) + 0.15 * np.sin(6 * np.pi * phase) # The overtone keeps it audible on small speakers
    return np.round(wave * 15) / 15 * envelope(t, seconds, 0.7)


@cache
def growl_note(pitch, seconds):
    """A loud synth bass: two sawtooths out of tune with each other, snapping open then closing, over a clean low tone."""
    t = span(seconds + 0.03)
    cutoff = 420 + 2000 * np.exp(-t / 0.09)
    out = np.zeros_like(t)
    for tuning in (-0.09, 0.09):
        base = frequency(pitch + tuning)
        for n in range(1, int(2800 / base) + 1):
            place = n * base / cutoff
            out += np.sin(2 * np.pi * n * base * t) / n * (1 + 1.2 * np.exp(-((place - 1) / 0.25) ** 2)) / (1 + place ** 4)
    out = signal.sosfilt(signal.butter(1, 130, "high", fs=RATE, output="sos"), np.tanh(2 * out)) + 0.18 * np.sin(2 * np.pi * frequency(pitch) * t)
    return out * np.minimum(t / 0.004, 1) * np.clip((seconds + 0.03 - t) / 0.03, 0, 1)


def thump_note(pitch, seconds, sound):
    """A deep thump that drops onto its note, matching the one in music_marker.html."""
    t = span(seconds)
    phase = 2 * np.pi * np.cumsum(frequency(pitch) * (1 + sound["drop"] * np.exp(-t / 0.035))) / RATE
    shape = 0.6 * np.minimum(t / sound["punch"], 1) * np.exp(-np.maximum(t - sound["punch"], 0) / sound["ring"])
    out = lowpass(np.tanh(sound["grit"] * np.sin(phase) * shape), sound["bright"], 2)
    return out / np.max(np.abs(out)) * np.clip((seconds - t) / 0.02, 0, 1)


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


@cache
def great_bell(pitch, third):
    """A huge cathedral bell: a deep hum under the strike, the bright parts dying away first, then damped before it runs on."""
    t = span(2.0)
    parts = ((0.5, 0.9, 2.4), (1, 1.0, 1.8), (third, 0.45, 1.2), (1.5, 0.35, 1.0), (2, 0.9, 1.3), (2.51, 0.45, 0.8), (3.01, 0.5, 0.7), (4.17, 0.45, 0.5), (5.43, 0.35, 0.3), (6.8, 0.25, 0.2))
    base = frequency(pitch)
    ring = sum(gain * np.sin(2 * np.pi * base * ratio * t) * (1 + 0.25 * np.sin(2 * np.pi * (0.5 + ratio / 4) * t)) * np.exp(-t / time) for ratio, gain, time in parts)
    strike = 1.6 * band(noise(t, 77), 300, 1500) * decay(t, 0.04, 0.002)
    struck = (ring + strike) * np.minimum(t / 0.003, 1)
    nave = lowpass(noise(t, int(pitch * 10)), 1800, 1) * np.exp(-t / 0.22) * np.clip((t - 0.03) / 0.03, 0, 1)
    nave = signal.sosfilt(signal.butter(2, 120, "high", fs=RATE, output="sos"), nave)
    echoed = signal.fftconvolve(struck, nave / np.sqrt(np.sum(nave ** 2)))[:len(t)]
    damper = np.exp(-np.maximum(t - 0.6, 0) / 0.28) * np.minimum((t[-1] - t) / 0.2, 1)
    return (struck + 0.25 * echoed) * damper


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
    def __init__(self, tempo, bars, intro):
        self.step = 60 / tempo / 4
        self.length = int(round(bars * 16 * self.step * RATE))
        self.loop = int(round(intro * 16 * self.step * RATE))
        self.sides = np.zeros((2, self.length))
        self.volume = 1.0
        self.low = np.zeros(self.length) # Thumps, kept apart from the band, which dips under them
        self.dip = np.ones(self.length)

    def places(self, at, count):
        places = int(at * self.step * RATE) + np.arange(count)
        return np.where(places >= self.length, places - self.length + self.loop, places) % self.length

    def add_thump(self, at, part, level):
        self.low[self.places(at, len(part))] += part * level
        t = span(0.4)
        dip = 1 - 0.55 * np.minimum(t / 0.006, 1) * np.exp(-t / 0.09)
        places = self.places(at, len(t))
        self.dip[places] = np.minimum(self.dip[places], dip)

    def add(self, at, part, level, pan=0.0):
        """Adds a part at a sixteenth, wrapping what runs past the end to where it loops. Pan is -1 left to 1 right."""
        part = part * self.volume
        places = self.places(at, len(part))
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
    if style.get("toll"):
        for tuning, pan in ((0.0, -0.4), (0.06, 0.4)):
            third = 1.2 if shape[1] == 3 else 1.26
            song.add(at, great_bell(low + tuning, third), 0.27, pan)
            song.add(at, great_bell(low + 12 + tuning, third), 0.085, -pan) # Helps small speakers carry it
        song.add(at, drum("T", at), 0.45)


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


def add_thumps(song, marked):
    sound = marked["settings"]
    thumps = sorted(marked["markers"], key=lambda thump: thump["step"])
    ends = [thump["step"] for thump in thumps[1:]] + [song.length / RATE / song.step]
    for thump, end in zip(thumps, ends):
        length = min(thump["length"], end - thump["step"]) # Each one stops where the next starts
        song.add_thump(thump["step"], thump_note(33 + thump["pitch"], length * song.step, sound), THUMP_LEVEL * sound["volume"] / sound["music"])


def clear_rumble(low, loop):
    """Takes out what is too low to hear, which only strains headphones and amplifiers."""
    out = signal.sosfilt(signal.butter(4, 32, "high", fs=RATE, output="sos"), np.concatenate([low, low[loop:]]))
    if loop == 0:
        return out[len(low):]
    out = out[:len(low)]
    size = RATE // 40
    fade = np.linspace(0, 1, size)
    out[-size:] = out[-size:] * (1 - fade) + out[loop - size:loop] * fade
    return out


def read_markers(name):
    path = MARKERS / (name + ".json")
    return json.loads(path.read_text(encoding="utf-8")) if path.exists() else None


def play_hats(song, at, roll):
    """Crisp hi-hats on every eighth, ringing between the beats, with a quick roll into the next part."""
    starts = list(range(0, 12 if roll else 16, 2)) + ([12 + i / 2 for i in range(8)] if roll else [])
    for start in starts:
        ringing = start % 4 == 2 and start < 12
        t = span(0.16 if ringing else 0.05)
        hat = signal.sosfilt(signal.butter(2, [5500, 12500], "band", fs=RATE, output="sos"), noise(t, 700 + int(start * 2)))
        level = 1.0 if ringing else 0.5 + 0.5 * (start - 12) / 4 if roll and start >= 12 else 0.6
        song.add(at + start, hat * decay(t, 0.045 if ringing else 0.014, 0.001), HAT_LEVEL * level, 0.25 if start % 4 else -0.15)


def build(tempo, parts, hall, intro, crisp, marked=None):
    song = Song(tempo, sum(len(bars) for _, _, bars in parts), intro)
    thumped = {int(thump["step"] // 16) for thump in marked["markers"]} if marked else set()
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
                song.add(at + start, bass_note(root + over, length * song.step), 0.08 if at // 16 in thumped else 0.14 if "growl" in style else 0.3)
            for start, length, over in style.get("growl", []):
                song.add(at + start, growl_note(root + over, length * song.step), 0.46)
            first = index == 0 or style["second"] == "none" and index % 2 == 0
            if "crash_every" in style:
                first = index % style["crash_every"] == 0
            first = first and style.get("crash", True)
            fill = index == len(bars) - 1 and style.get("fill", True)
            pattern = style["drums"][index % len(style["drums"])]
            pattern = "".join("." if kind == "K" and at // 16 in thumped else kind for kind in pattern) # A thump takes the kick's place
            play_drums(song, at, pattern, first, fill, name in ("grand_rise", "lake_rise"), at)
            if style.get("hats"):
                play_hats(song, at, index == len(bars) - 1)
            if cut:
                song.add(at - 4, drum("R", at), 0.8)
            at += 16
    sides = song.sides
    out = finish(echo(sides, hall) if hall > 0 else sides, song.loop, crisp)
    # After the rest is evened out, so thumps add to it instead of pushing it down
    if marked:
        add_thumps(song, marked)
        out = out * signal.resample_poly(song.dip, OUT_RATE, RATE, padtype="line")[:, None] + signal.resample_poly(clear_rumble(song.low, song.loop), OUT_RATE, RATE)[:, None]
    return out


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


def finish(sides, loop, crisp):
    """The old sound chip's texture, smoothed, unless it should be crisp. Worked on with its loop either side so the filters join up."""
    out = []
    for side in sides:
        x = np.concatenate([np.zeros_like(side) if loop else side, side, side[loop:]])
        x = signal.sosfilt(signal.butter(2, 35, "high", fs=RATE, output="sos"), x)
        x = np.tanh(0.75 * x / np.percentile(np.abs(x), 99.5)) # Drives it a little, for punch
        if crisp:
            x = x + CRISP_LIFT * signal.sosfilt(signal.butter(1, 4000, "high", fs=RATE, output="sos"), x)
            x = lowpass(x, CRISP_CUTOFF, 4)
        else:
            small = np.round(signal.resample_poly(x, 1, 3) * 255) / 255
            x = lowpass(np.repeat(small, 3), CUTOFF, 4)
        frames = int(round(len(side) * OUT_RATE / RATE))
        x = signal.resample_poly(x, OUT_RATE, RATE)
        out.append(x[frames:2 * frames])
    out = np.array(out).T
    if loop:
        # The last moment blends into what came before the loop the first time, so jumping back is smooth
        start = int(round(loop * OUT_RATE / RATE))
        size = OUT_RATE // 40
        fade = np.linspace(0, 1, size)[:, None]
        out[-size:] = out[-size:] * (1 - fade) + out[start - size:start] * fade
    out *= 10 ** ((LOUDNESS - average(out, OUT_RATE)) / 20)
    return out


def average(x, rate):
    """Loudness over the whole song, in LUFS."""
    return -0.691 + 10 * np.log10(sum(np.mean(weigh(x[:, side], rate) ** 2) for side in range(2)))


def report(name, tempo, parts, hall, intro, crisp):
    """Prints how a song measures, and returns whether something is off."""
    x, rate = soundfile.read(OUT_DIR / (name + ".ogg"))
    mono = x.mean(axis=1)
    power = np.abs(np.fft.rfft(mono)) ** 2
    bins = np.fft.rfftfreq(len(mono), 1 / rate)
    share = lambda low, high: 100 * power[(bins >= low) & (bins < high)].sum() / power.sum()
    level, peak, harsh, sharp = average(x, rate), np.max(np.abs(x)), share(2500, 6000), share(6000, rate)
    start = round(intro * 240 / tempo * rate)
    jump = np.max(np.abs(x[start] - x[-1]))
    usual = np.percentile(np.abs(np.diff(x, axis=0)), 99.9)
    expected = int(round(round(sum(len(bars) for _, _, bars in parts) * 240 / tempo * RATE) * OUT_RATE / RATE))
    print(f"{name}: {len(x) / rate:.1f} s, loudness {level:.1f}, peak {peak:.2f}, harsh {harsh:.1f}%, sharp {sharp:.1f}%")
    print(f"  loop: {len(x) - expected} frames off, seam step {jump:.4f} (usual fastest {usual:.4f})")
    at = 0
    for style, _, bars in parts:
        size = int(len(bars) * 240 / tempo * rate)
        print(f"  {style:11s} {at / rate:5.1f} s  loudness {average(x[at:at + size], rate):.1f}")
        at += size
    room = THUMP_ROOM if read_markers(name) else 0
    return not LOUDNESS - 1 <= level <= LOUDNESS + 1 + room or peak > 0.7 or harsh > 20 or sharp > (8 if crisp else 2) or jump > usual or len(x) != expected


def main():
    names = [name for name in sys.argv[1:] if name in SONGS] or list(SONGS)
    if "--check" not in sys.argv:
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        for name in names:
            x = build(*SONGS[name], read_markers(name))
            with soundfile.SoundFile(OUT_DIR / (name + ".ogg"), "w", OUT_RATE, 2, format="OGG", subtype="VORBIS") as out:
                for start in range(0, len(x), OUT_RATE):
                    out.write(x[start:start + OUT_RATE])
    bad = [name for name in names if report(name, *SONGS[name])]
    print("out of balance: " + ", ".join(bad) if bad else "all in balance")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
