"""Builds every sound effect into app/assets/sounds. Needs numpy and scipy.

    python tools/make_sounds.py            build the sounds and print the balance report
    python tools/make_sounds.py --check    only report on the sounds already built

Each sound goes through one of three paths so the set has an early arcade texture:
    chip     8-bit at 12 kHz, for menus, pickups and other blips
    sample   4-bit ADPCM at 8 kHz, for impacts, like the sample chips of the time
    synth    12-bit at 16 kHz, for FM tones, whooshes and jingles
Then it is smoothed, set to its target loudness, and written as 16-bit 24 kHz mono.
"""
import sys
import wave
from pathlib import Path

import numpy as np
from scipy import signal

RATE = 48000
OUT_RATE = 24000
OUT_DIR = Path(__file__).resolve().parent.parent / "app" / "assets" / "sounds"
PEAK_LIMIT = 0.7

PATHS = {
    "chip": {"divide": 4, "cutoff": 4200},
    "sample": {"divide": 6, "cutoff": 3400},
    "synth": {"divide": 3, "cutoff": 5000},
}

STEPS = [int(min(32767, 7 * 1.1 ** i)) for i in range(89)]
STEP_MOVE = [-1, -1, -1, -1, 2, 4, 6, 8]

SOUNDS = {}


def sound(path, loudness):
    """Registers a sound with the path it goes through and how loud it should end up."""
    def wrap(build):
        SOUNDS[build.__name__] = (build, path, loudness)
        return build
    return wrap


def span(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def decay(t, time, attack=0.003):
    return np.minimum(t / attack, 1.0) * np.exp(-t / time)


def swell(t, peak):
    """Rises to its loudest partway through, then falls away."""
    place = t / t[-1]
    return np.where(place < peak, np.sin(place / peak * np.pi / 2) ** 2, np.cos((place - peak) / (1 - peak) * np.pi / 2) ** 2)


def glide(t, start, end, time=None):
    """A frequency falling or rising from start to end."""
    if time is None:
        return start * (end / start) ** (t / t[-1])
    return end + (start - end) * np.exp(-t / time)


def phase_of(frequency, t):
    return np.cumsum(np.broadcast_to(frequency, t.shape)) / RATE


def sine(frequency, t):
    return np.sin(2 * np.pi * phase_of(frequency, t))


def triangle(frequency, t):
    return 4 * np.abs(phase_of(frequency, t) % 1 - 0.5) - 1


def pulse(frequency, t, duty=0.5):
    return np.where(phase_of(frequency, t) % 1 < duty, 1.0, -1.0) - (2 * duty - 1)


def fm(frequency, t, ratio, amount):
    modulator = np.sin(2 * np.pi * phase_of(np.asarray(frequency) * ratio, t))
    return np.sin(2 * np.pi * phase_of(frequency, t) + amount * modulator)


def noise(t, seed):
    return np.random.default_rng(seed).uniform(-1, 1, len(t))


def lowpass(x, cutoff, order=2):
    return signal.sosfilt(signal.butter(order, cutoff, "low", fs=RATE, output="sos"), x)


def band(x, low, high):
    return signal.sosfilt(signal.butter(1, [low, high], "band", fs=RATE, output="sos"), x)


def sweep_band(x, centre, width=0.6):
    """A band of noise whose centre moves, built from overlapping filtered blocks."""
    size = 1024
    window = signal.windows.hann(size, sym=False)
    out = np.zeros(len(x) + size)
    padded = np.concatenate([x, np.zeros(size)])
    for start in range(0, len(x), size // 2):
        middle = centre[min(start, len(centre) - 1)]
        block = padded[start:start + size]
        spectrum = np.fft.rfft(block * window[:len(block)], size)
        bins = np.maximum(np.fft.rfftfreq(size, 1 / RATE), 1)
        spectrum *= np.exp(-0.5 * (np.log2(bins / middle) / width) ** 2)
        out[start:start + size] += np.fft.irfft(spectrum, size)
    return out[:len(x)]


def note(name):
    letter = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}[name[0]]
    sharp = 1 if "#" in name else 0
    return 440.0 * 2 ** ((letter + sharp - 9) / 12 + int(name[-1]) - 4)


def mix(length, *parts):
    """Adds (start, samples) parts together into a sound of the given length."""
    out = np.zeros(int(length * RATE))
    for start, part in parts:
        begin = int(start * RATE)
        part = part[:max(0, len(out) - begin)]
        out[begin:begin + len(part)] += part
    return out


def bell(frequency, seconds=0.5, ratio=2.0, bright=1.2):
    t = span(seconds)
    return fm(frequency, t, ratio, bright * np.exp(-t / 0.12)) * decay(t, seconds / 4)


def brass(frequency, seconds):
    t = span(seconds)
    shape = np.minimum(t / 0.02, 1) * np.minimum((seconds - t) / 0.06, 1)
    wobble = 1 + 0.004 * np.sin(2 * np.pi * 5.5 * t) * np.minimum(t / 0.3, 1)
    return fm(frequency * wobble, t, 1.0, 1.1 * shape) * shape * np.exp(-t / (seconds * 1.4))


def bass(frequency, seconds):
    t = span(seconds)
    return (triangle(frequency, t) + 0.3 * fm(frequency, t, 2, 0.8)) * decay(t, seconds / 2, 0.006)


def tune(beat, lead, low=(), tail=0.5, voice=brass):
    """A jingle from (note, beats) lists: a lead with a harmony bass under it. "-" rests."""
    parts = []
    ends = []
    for line, instrument, level in ((lead, voice, 0.6), (low, bass, 0.5)):
        at = 0.0
        for name, beats in line:
            if name != "-":
                parts.append((at, level * instrument(note(name), beats * beat + 0.12)))
            at += beats * beat
        ends.append(at)
    return mix(max(ends) + tail, *parts)


def impact(seconds, top, bottom, body, crack, crack_band, seed):
    """A falling thump with a burst of noise on the front."""
    t = span(seconds)
    thump = sine(glide(t, top, bottom, 0.03), t) * decay(t, body)
    knock = triangle(glide(t, top * 2.2, bottom * 2, 0.02), t) * decay(t, body * 0.35)
    burst = band(noise(t, seed), *crack_band) * decay(t, crack, 0.001) * 3.2
    return np.tanh(1.3 * (thump + 0.4 * knock + burst))


def whoosh(seconds, start, end, peak, seed):
    t = span(seconds)
    return sweep_band(noise(t, seed), glide(t, start, end)) * swell(t, peak)


@sound("sample", -20)
def hit_light():
    return impact(0.16, 300, 120, 0.04, 0.022, (800, 3200), 1)


@sound("sample", -18)
def hit_medium():
    return impact(0.24, 260, 85, 0.065, 0.035, (650, 2900), 2)


@sound("sample", -16)
def hit_heavy():
    low = impact(0.4, 230, 58, 0.11, 0.055, (450, 2500), 3)
    t = span(0.4)
    return low + 0.35 * lowpass(noise(t, 4), 700) * decay(t, 0.09)


@sound("synth", -22)
def block():
    t = span(0.16)
    shell = fm(glide(t, 480, 360, 0.04), t, 1.41, 1.2 * np.exp(-t / 0.03)) * decay(t, 0.035)
    return shell + 0.5 * sine(150, t) * decay(t, 0.03) + 0.8 * band(noise(t, 5), 900, 2800) * decay(t, 0.015)


@sound("synth", -30)
def whoosh_light():
    return whoosh(0.14, 1100, 2100, 0.4, 6)


@sound("synth", -28)
def whoosh_medium():
    return whoosh(0.19, 800, 1700, 0.45, 7)


@sound("synth", -26)
def whoosh_heavy():
    return whoosh(0.28, 480, 1300, 0.5, 8)


@sound("chip", -28)
def jump():
    t = span(0.16)
    return triangle(glide(t, 190, 400), t) * swell(t, 0.25)


@sound("sample", -28)
def land():
    return impact(0.12, 140, 70, 0.03, 0.02, (200, 900), 9)


@sound("synth", -28)
def dash():
    t = span(0.2)
    return whoosh(0.2, 1100, 420, 0.25, 10) + 0.15 * lowpass(noise(t, 11), 500) * swell(t, 0.2)


@sound("sample", -20)
def knockdown():
    t = span(0.35)
    sand = lowpass(noise(t, 12), 1100) * decay(t, 0.08, 0.01)
    return impact(0.35, 150, 48, 0.09, 0.03, (200, 800), 13) + 0.45 * sand


@sound("sample", -18)
def enemy_down():
    t = span(0.45)
    fall = 0.5 * triangle(glide(t, 420, 95), t) * decay(t, 0.16)
    return impact(0.45, 250, 70, 0.1, 0.04, (500, 2300), 14) + fall


@sound("sample", -15)
def ko():
    t = span(1.1)
    ring = 0.4 * fm(glide(t, 220, 70), t, 1.5, 1.4 * np.exp(-t / 0.3)) * decay(t, 0.4)
    blow = impact(1.1, 240, 42, 0.24, 0.07, (400, 2200), 15)
    late = np.roll(lowpass(blow, 900), int(0.17 * RATE)) * (t > 0.17) * 0.4
    return blow + ring + late


@sound("sample", -22)
def grab():
    return mix(0.2, (0, impact(0.1, 320, 180, 0.025, 0.02, (500, 1500), 16)), (0.07, impact(0.13, 220, 120, 0.035, 0.02, (350, 1200), 17)))


@sound("chip", -21)
def throw_tech():
    return mix(0.3, (0, 0.7 * bell(note("E5"), 0.2, 1.5)), (0.05, bell(note("B5"), 0.25, 1.5)))


@sound("synth", -21)
def special_spit():
    t = span(0.4)
    tone = fm(glide(t, 760, 260), t, 0.5, 1.5) * swell(t, 0.12)
    bubbles = sine(420 + 180 * np.sign(np.sin(2 * np.pi * 17 * t)), t) * swell(t, 0.3)
    return tone + 0.4 * lowpass(bubbles, 1500) + 0.5 * whoosh(0.4, 1400, 500, 0.15, 18)


@sound("synth", -20)
def special_rise():
    t = span(0.45)
    tone = fm(glide(t, 150, 620), t, 1.0, 1.4) * swell(t, 0.3)
    return tone + 0.9 * whoosh(0.45, 350, 1700, 0.35, 19)


@sound("synth", -22)
def special_spiral():
    t = span(0.6)
    turn = 0.55 + 0.45 * np.sin(2 * np.pi * 9 * t)
    return (whoosh(0.6, 500, 1000, 0.3, 20) * 1.2 + 0.4 * fm(240 + 60 * turn, t, 1.0, 1.0) * swell(t, 0.25)) * turn


@sound("sample", -21)
def special_roll():
    t = span(0.5)
    rumble = lowpass(noise(t, 21), 500) * (0.6 + 0.4 * np.sign(np.sin(2 * np.pi * 22 * t)))
    return (1.4 * lowpass(rumble, 900) + 0.5 * triangle(glide(t, 95, 150), t)) * swell(t, 0.2)


@sound("synth", -17)
def special_super():
    t = span(1.0)
    rise = fm(glide(t, 110, 440), t, 2.0, 1.2 * t) * swell(t, 0.5) * 0.5
    notes = [(0.07 * i, 0.4 * bell(note(n), 0.6)) for i, n in enumerate(["D4", "A4", "D5", "F5", "A5"])]
    return mix(1.0, (0, rise), *notes)


@sound("chip", -22)
def meter_full():
    return mix(0.55, *[(0.07 * i, 0.5 * bell(note(n), 0.3)) for i, n in enumerate(["G4", "C5", "E5", "G5"])])


@sound("chip", -19)
def collect():
    t = span(0.06)
    pop = sine(glide(t, 320, 780), t) * decay(t, 0.02)
    return mix(0.45, (0, pop), (0.04, 0.6 * bell(note("E5"), 0.2, 3.0, 0.5)), (0.11, 0.7 * bell(note("B5"), 0.34, 3.0, 0.5)))


@sound("chip", -22)
def reattach():
    return mix(0.45, *[(0.1 * i, 0.5 * lowpass(pulse(note(n), span(0.14)) * decay(span(0.14), 0.06), 1400)) for i, n in enumerate(["E4", "C4", "A3"])])


@sound("sample", -14.5)
def boss_slam():
    t = span(0.8)
    sand = lowpass(noise(t, 22), 900) * decay(t, 0.16, 0.008)
    return impact(0.8, 170, 36, 0.2, 0.06, (150, 900), 23) + 0.5 * sand


@sound("synth", -20)
def boss_swipe():
    return whoosh(0.6, 220, 720, 0.4, 24)


@sound("synth", -23)
def boss_ripple():
    parts = []
    for i in range(5):
        t = span(0.12)
        parts.append((0.11 * i, sine(glide(t, 380 + 60 * i, 640 + 60 * i), t) * swell(t, 0.25)))
    return mix(0.7, *parts)


@sound("sample", -20)
def bag():
    t = span(0.4)
    crinkle = band(noise(t, 25), 500, 2000) * (np.repeat(np.random.default_rng(26).uniform(0, 1, 40), len(t) // 40) ** 2)
    return impact(0.4, 220, 90, 0.06, 0.03, (300, 1200), 27) + 0.9 * crinkle * decay(t, 0.18)


@sound("sample", -26)
def bag_rustle():
    t = span(0.09)
    return band(noise(t, 28), 450, 1800) * decay(t, 0.03)


@sound("synth", -19)
def bag_escape():
    t = span(0.3)
    pop = sine(glide(t, 180, 520, 0.04), t) * decay(t, 0.06)
    return pop + 0.7 * whoosh(0.3, 600, 1600, 0.2, 29) + 0.4 * bell(note("A4"), 0.3)


@sound("synth", -18)
def boss_stagger():
    t = span(0.8)
    wobble = fm(glide(t, 340, 130) * (1 + 0.06 * np.sin(2 * np.pi * 8 * t)), t, 1.0, 1.2) * decay(t, 0.3, 0.01)
    return wobble + impact(0.8, 180, 50, 0.1, 0.04, (200, 900), 30)


@sound("sample", -19)
def quadrat():
    t = span(0.35)
    pipe = sum(sine(f, t) * decay(t, 0.07) for f in (310, 487, 742)) * 0.3
    return impact(0.35, 170, 70, 0.07, 0.03, (300, 1200), 31) + pipe


@sound("sample", -19)
def boss_rumble():
    t = span(2.2)
    quake = lowpass(noise(t, 32), 160, 3) * 4 + 0.5 * sine(46 + 5 * np.sin(2 * np.pi * 3 * t), t) + 0.35 * triangle(92, t)
    return quake * swell(t, 0.25)


@sound("sample", -20)
def clipboard():
    tap = impact(0.15, 420, 240, 0.03, 0.02, (500, 1600), 33)
    return mix(0.4, (0, tap), (0.11, 0.45 * tap), (0.19, 0.2 * tap))


@sound("chip", -29)
def menu_move():
    t = span(0.05)
    return triangle(620, t) * decay(t, 0.02)


@sound("chip", -25)
def menu_select():
    return mix(0.22, (0, 0.6 * bell(note("G4"), 0.1, 1.0, 0.8)), (0.06, 0.7 * bell(note("D5"), 0.16, 1.0, 0.8)))


@sound("chip", -26)
def menu_back():
    return mix(0.2, (0, 0.6 * bell(note("D5"), 0.1, 1.0, 0.8)), (0.06, 0.6 * bell(note("G4"), 0.14, 1.0, 0.8)))


@sound("chip", -25)
def pause():
    return mix(0.3, (0, 0.6 * bell(note("C5"), 0.12, 1.0, 0.8)), (0.08, 0.6 * bell(note("A4"), 0.12, 1.0, 0.8)), (0.16, 0.6 * bell(note("C5"), 0.14, 1.0, 0.8)))


@sound("chip", -29)
def tally_tick():
    t = span(0.06)
    return triangle(note("A5"), t) * decay(t, 0.02)


@sound("chip", -23)
def continue_tick():
    t = span(0.2)
    return (triangle(note("A4"), t) + 0.4 * sine(note("A3"), t)) * decay(t, 0.06)


@sound("synth", -20)
def go():
    return mix(0.7, *[(0.13 * i, 0.6 * bell(note(n), 0.35, 1.0)) for i, n in enumerate(["A4", "D5", "A4", "D5"])])


@sound("synth", -19)
def stage_start():
    return tune(0.12, [("D4", 1), ("F4", 1), ("A4", 1), ("G4", 2), ("-", 0.5), ("C5", 0.5), ("D5", 4)],
                [("D2", 2), ("D2", 1), ("G2", 2), ("A2", 1), ("D2", 4)])


@sound("synth", -19)
def round_start():
    strike = bell(note("D4"), 1.0, 1.41, 1.6)
    return mix(1.1, (0, strike), (0, 0.5 * bass(note("D2"), 0.8)))


@sound("synth", -18)
def fight():
    return mix(0.8, (0, 0.5 * brass(note("D4"), 0.18)), (0.16, 0.5 * brass(note("A4"), 0.45)), (0.16, 0.5 * brass(note("D5"), 0.45)), (0.16, 0.6 * bass(note("D2"), 0.5)))


@sound("synth", -18)
def stage_clear():
    return tune(0.13, [("F4", 1), ("G4", 1), ("A4", 2), ("C5", 1), ("A4", 1), ("D5", 2), ("E5", 1), ("F5", 1), ("D5", 5)],
                [("F2", 2), ("F2", 2), ("C3", 2), ("G2", 2), ("A2", 2), ("D2", 5)])


@sound("synth", -20)
def game_over():
    return tune(0.22, [("A4", 1.5), ("G4", 0.5), ("F4", 1.5), ("E4", 0.5), ("C4", 2), ("D4", 4)],
                [("D3", 2), ("A2", 2), ("C3", 2), ("D2", 4)])


@sound("synth", -18)
def victory():
    return tune(0.15, [("D4", 1), ("A4", 1), ("G4", 1), ("A4", 1), ("C5", 2), ("B4", 1), ("G4", 1), ("A4", 3), ("-", 1),
                       ("D5", 1), ("C5", 1), ("D5", 1), ("E5", 1), ("F5", 2), ("E5", 1), ("C5", 1), ("D5", 7)],
                [("D2", 2), ("D2", 2), ("F2", 2), ("G2", 2), ("D2", 2), ("A2", 2), ("F2", 2), ("F2", 2), ("C3", 2), ("A2", 2), ("D2", 7)], 0.8)


def adpcm(x):
    """Down to 4 bits a sample and back, which gives the grain of an old sample chip."""
    guess, index = 0, 0
    out = np.empty(len(x))
    for i, value in enumerate(np.round(x * 28000).astype(int)):
        step = STEPS[index]
        gap = value - guess
        size = min(7, abs(gap) * 4 // step)
        change = step * (2 * size + 1) // 8
        guess = int(np.clip(guess + (change if gap >= 0 else -change), -32768, 32767))
        index = int(np.clip(index + STEP_MOVE[size], 0, 88))
        out[i] = guess / 28000
    return out


def weigh(x, rate):
    """Filters a sound the way the ear hears loudness: less bass, more upper mids."""
    x = signal.resample_poly(x, RATE, rate) if rate != RATE else x
    x = signal.lfilter([1.53512486, -2.69169619, 1.19839281], [1, -1.69065929, 0.73248077], x)
    return signal.lfilter([1, -2, 1], [1, -1.99004745, 0.99007225], x)


def loudness(x, rate):
    """The loudest tenth of a second, in LUFS."""
    size = RATE // 10
    power = np.concatenate([np.zeros(size), weigh(x, rate) ** 2, np.zeros(size)])
    total = np.cumsum(power)
    return -0.691 + 10 * np.log10(max(1e-12, np.max(total[size:] - total[:-size]) / size))


def limit(x):
    """Rounds off peaks over the limit instead of clipping them."""
    knee = PEAK_LIMIT * 0.7
    over = np.abs(x) > knee
    out = x.copy()
    room = PEAK_LIMIT - knee
    out[over] = np.sign(x[over]) * (knee + room * np.tanh((np.abs(x[over]) - knee) / room))
    return out


def finish(x, path, target):
    settings = PATHS[path]
    x = signal.sosfilt(signal.butter(2, 35, "high", fs=RATE, output="sos"), x)
    x = x / max(1e-9, np.max(np.abs(x))) * 0.9
    tail = min(len(x), int(0.015 * RATE))
    x[-tail:] *= np.linspace(1, 0, tail)

    small = signal.resample_poly(x, 1, settings["divide"])
    if path == "chip":
        small = np.round(small * 127) / 127
    elif path == "sample":
        small = adpcm(small)
    else:
        small = np.round(small * 2047) / 2047
    x = lowpass(np.repeat(small, settings["divide"]), settings["cutoff"], 4)
    x[-tail:] *= np.linspace(1, 0, tail)

    x = signal.resample_poly(x, OUT_RATE, RATE)
    for _ in range(4):
        x = limit(x * 10 ** ((target - loudness(x, OUT_RATE)) / 20))
    return x


def build_all():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for name, (build, path, target) in SOUNDS.items():
        samples = np.round(finish(build(), path, target) * 32767).astype("<i2")
        with wave.open(str(OUT_DIR / (name + ".wav")), "wb") as out:
            out.setnchannels(1)
            out.setsampwidth(2)
            out.setframerate(OUT_RATE)
            out.writeframes(samples.tobytes())


def report():
    """Prints how each sound measures, and returns how many are out of balance."""
    problems = 0
    print(f"{'sound':16} {'path':7} {'secs':>5} {'loud':>6} {'want':>6} {'peak':>5} {'harsh':>6} {'top':>5}")
    for name, (_, path, target) in SOUNDS.items():
        with wave.open(str(OUT_DIR / (name + ".wav")), "rb") as source:
            rate = source.getframerate()
            x = np.frombuffer(source.readframes(source.getnframes()), "<i2") / 32768
        power = np.abs(np.fft.rfft(weigh(x, rate))) ** 2
        bins = np.fft.rfftfreq(2 * (len(power) - 1), 1 / RATE)
        harsh = power[(bins >= 2500) & (bins < 6000)].sum() / power.sum()
        top = power[bins >= 6000].sum() / power.sum()
        loud, peak = loudness(x, rate), np.max(np.abs(x))
        jump_in, jump_out = abs(x[0]), abs(x[-1])
        faults = []
        if abs(loud - target) > 1.0:
            faults.append("loudness")
        if peak > PEAK_LIMIT + 0.02:
            faults.append("peak")
        if harsh > 0.2 or top > 0.02:
            faults.append("harsh")
        if max(jump_in, jump_out) > 0.02:
            faults.append("click")
        problems += bool(faults)
        print(f"{name:16} {path:7} {len(x) / rate:5.2f} {loud:6.1f} {target:6.1f} {peak:5.2f} {harsh:6.1%} {top:5.1%} {' '.join(faults)}")
    print(f"{len(SOUNDS)} sounds, {problems} out of balance")
    return problems


if __name__ == "__main__":
    if "--check" not in sys.argv:
        build_all()
    sys.exit(1 if report() else 0)
