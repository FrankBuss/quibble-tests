#!/usr/bin/env python3
"""Music and sound for "Little Light", made from scratch with numpy and timed
to the story in little_light.c.

usage: python3 soundtrack.py out.wav
"""
import sys
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
DUR = 60.0
N = int(SR * DUR)
TWO_PI = 2 * np.pi
rng = np.random.default_rng(11)

# the story, as in little_light.c
PLOP, PLOP_SPROUT, PLOP_LEAF = 8.0, 10.45, 36.6
HICCUP = 8.12
SHINE_1, SHINE_2, SHINE_3, SHINE_4 = 12.0, 16.6, 23.6, 40.0
RAIN_ENDS = (44.0, 48.5)
WAKE = (41.6, 47.5)

dry = np.zeros((N, 2))
wet = np.zeros((N, 2))      # what goes into the reverb


def hz(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def smooth(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


def ramp(t, a, b):
    return smooth((t - a) / (b - a))


def put(start, sig, pan=0.0, gain=1.0, send=0.3):
    """mix a mono or stereo sound in at `start` seconds"""
    i0 = int(round(start * SR))
    if sig.ndim == 1:
        a = (pan + 1) * np.pi / 4
        sig = np.stack([sig * np.cos(a), sig * np.sin(a)], axis=1)
    if i0 < 0:
        sig = sig[-i0:]
        i0 = 0
    n = min(len(sig), N - i0)
    if n > 0:
        dry[i0:i0 + n] += gain * sig[:n]
        wet[i0:i0 + n] += gain * send * sig[:n]


def band(sig, lo, hi):
    sos = signal.butter(2, [lo, hi], "bandpass", fs=SR, output="sos")
    return signal.sosfilt(sos, sig, axis=0)


# ---------------------------------------------------------------------------
# instruments
# ---------------------------------------------------------------------------

def box(m, ring=1.0, bright=1.0):
    """music box"""
    f = hz(m)
    dur = 2.2 * ring
    t = np.arange(int(dur * SR)) / SR
    out = np.zeros(len(t))
    for ratio, amp, tau in ((1, 1.0, 0.50), (2.0, 0.28, 0.30), (3.01, 0.14, 0.18),
                            (4.17, 0.10, 0.10), (6.3, 0.05, 0.05)):
        if f * ratio < 0.45 * SR:
            a = amp * (bright if ratio > 2.5 else 1.0)
            out += a * np.sin(TWO_PI * f * ratio * t) * np.exp(-t / (tau * ring))
    out *= (1 - np.exp(-t / 0.0015)) * smooth((dur - t) / 0.05)
    return out * min(1.0, (880.0 / f) ** 0.35)


def pluck(m, ring=1.0):
    """a plucked string"""
    f = hz(m)
    dur = 0.9 * ring
    t = np.arange(int(dur * SR)) / SR
    out = np.zeros(len(t))
    for h in range(1, 9):
        if f * h < 0.45 * SR:
            out += np.sin(TWO_PI * f * h * t) / h * np.exp(-t * (2.5 + 1.8 * h) / ring)
    return out * (1 - np.exp(-t / 0.001)) * smooth((dur - t) / 0.03)


def flute(m, dur):
    """a soft voice that can hold a note"""
    t = np.arange(int((dur + 0.15) * SR)) / SR
    vib = 0.005 * smooth((t - 0.15) / 0.3) * np.sin(TWO_PI * 5.3 * t)
    ph = TWO_PI * np.cumsum(hz(m) * (1 + vib)) / SR
    tone = np.sin(ph) + 0.20 * np.sin(2 * ph) + 0.05 * np.sin(3 * ph)
    return tone * smooth(t / 0.05) * (1 - smooth((t - dur) / 0.15))


def bass(m, dur):
    t = np.arange(int((dur + 0.2) * SR)) / SR
    f = hz(m)
    tone = (np.sin(TWO_PI * f * t) + 0.35 * np.sin(2 * TWO_PI * f * t)
            + 0.12 * np.sin(3 * TWO_PI * f * t))
    return tone * smooth(t / 0.04) * np.exp(-t / (0.9 * dur)) * (1 - smooth((t - dur) / 0.2))


def pad(notes, start, end, level, bright, attack=0.5, release=1.6):
    """a held chord, a little different in each ear"""
    t = np.arange(int((end - start + release) * SR)) / SR
    env = smooth(t / attack) * (1 - smooth((t - (end - start)) / release))
    out = np.zeros((len(t), 2))
    for m in notes:
        for side, cents in ((0, -6), (1, 7)):
            f = hz(m + cents / 100)
            ph = rng.uniform(0, TWO_PI)
            tone = np.zeros(len(t))
            for h in range(1, 6):
                tone += np.sin(TWO_PI * f * h * t + h * ph) / h ** (3.0 - bright)
            beat = 1 + 0.08 * np.sin(TWO_PI * rng.uniform(0.15, 0.4) * t
                                     + rng.uniform(0, TWO_PI))
            out[:, side] += tone * beat
    put(start, out * (env * level / len(notes))[:, None], send=0.5)


def drop(size=1.0):
    """a drop of water: two short notes that slide up"""
    t = np.arange(int(0.30 * SR)) / SR
    out = np.zeros(len(t))
    for delay, f0, amp in ((0.0, 620 / size, 1.0), (0.075, 930 / size, 0.45)):
        tt = np.clip(t - delay, 0, None)
        f = f0 * (1 + 1.3 * (1 - np.exp(-tt / 0.02)))
        ph = TWO_PI * np.cumsum(f) / SR
        out += (amp * np.sin(ph) * np.exp(-tt / 0.05) * (t >= delay)
                * (1 - np.exp(-tt / 0.002)))
    click = rng.standard_normal(len(t)) * np.exp(-t / 0.006) * 0.25
    return out + band(click, 2500, 12000)


def sweep(start, dur, level):
    """the breath it takes before it shines"""
    n = int(dur * SR)
    u = np.arange(n) / n
    noise = rng.standard_normal((n, 2))
    out = np.zeros((n, 2))
    bands = ((300, 700), (700, 1600), (1600, 3600), (3600, 8000))
    for k, (lo, hi) in enumerate(bands):
        near = np.clip(1 - np.abs(u * (len(bands) - 1) - k), 0, 1)
        out += band(noise, lo, hi) * near[:, None]
    env = u ** 2 * (1 - smooth((u - 0.93) / 0.07))
    put(start, out * env[:, None], gain=level, send=0.5)


def shine(at, root, size=1.0):
    """it shines: a run of bells, a shimmer above, something warm below"""
    for k, step in enumerate((0, 4, 7, 12, 16, 19, 24)):
        put(at + 0.045 * k, box(root + step, ring=1.3, bright=1.5),
            pan=-0.5 + k / 6, gain=0.13 * size, send=0.6)

    t = np.arange(int(4.0 * SR)) / SR
    out = np.zeros((len(t), 2))
    for step in (12, 19, 24, 28, 31):
        for side in (0, 1):
            f = hz(root + step) * (1 + rng.uniform(-0.003, 0.003))
            out[:, side] += (np.sin(TWO_PI * f * t + rng.uniform(0, TWO_PI))
                             * (1 + 0.5 * np.sin(TWO_PI * rng.uniform(2, 5) * t
                                                 + rng.uniform(0, TWO_PI))))
    env = smooth(t / 0.06) * np.exp(-t / 1.1)
    put(at, out * env[:, None], gain=0.012 * size, send=0.8)

    t = np.arange(int(0.7 * SR)) / SR
    f = 55 + 60 * np.exp(-t / 0.08)
    warm = np.sin(TWO_PI * np.cumsum(f) / SR) * np.exp(-t / 0.22) * smooth(t / 0.005)
    put(at, warm, gain=0.22 * size, send=0.1)

    t = np.arange(int(1.2 * SR)) / SR
    air = band(rng.standard_normal((len(t), 2)), 3000, 11000)
    put(at, air * np.exp(-t / 0.3)[:, None], gain=0.03 * size, send=0.6)


# ---------------------------------------------------------------------------
# writing music down
# ---------------------------------------------------------------------------

STEPS = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    step, rest = STEPS[name[0]], name[1:]
    if rest[0] == "#":
        step, rest = step + 1, rest[1:]
    elif rest[0] == "b":
        step, rest = step - 1, rest[1:]
    return 12 * (int(rest) + 1) + step


def tune(text):
    """'A5 . F#5 -' -> (eighth, note, length): a dot holds, a dash is a rest"""
    marks = text.replace("|", " ").split()
    notes, i = [], 0
    while i < len(marks):
        if marks[i] in ".-":
            i += 1
            continue
        j = i + 1
        while j < len(marks) and marks[j] == ".":
            j += 1
        notes.append((i, midi(marks[i]), j - i))
        i = j
    return notes


# (bass note, the chord as the pad plays it)
CHORDS = {
    "Bm": (47, [47, 54, 59, 62, 66]),
    "G": (43, [43, 50, 59, 62, 66]),
    "A": (45, [45, 52, 57, 61, 64]),
    "As": (45, [45, 52, 57, 62, 64, 67]),
    "D": (38, [38, 45, 54, 57, 62, 66]),
    "D/F#": (42, [42, 50, 57, 62, 66]),
    "Em": (40, [40, 47, 55, 59, 62, 66]),
    "G/D": (38, [38, 50, 55, 59, 62]),
    "Gm": (43, [43, 50, 58, 62, 64]),
    "D9": (38, [38, 45, 54, 57, 64, 66]),
}


def play(start, end, num_bars, melody, chords, voice=0.0, strings=0.0, low=0.0,
         bells=0.2, above=0.0, level=0.12, bright=0.8):
    """a few bars of six eighths, fitted between two moments of the story"""
    eighth = (end - start) / (6 * num_bars)

    for i, m, length in tune(melody):
        at = start + i * eighth + rng.uniform(-0.004, 0.004)
        put(at, box(m, ring=max(0.8, 0.5 * length)), pan=0.15, gain=bells,
            send=0.45)
        if above:
            put(at, box(m + 12, ring=0.8, bright=1.4), pan=-0.3, gain=above,
                send=0.6)
        if voice:
            put(at, flute(m, length * eighth * 0.97), pan=-0.1, gain=voice,
                send=0.45)

    b = 0
    while b < len(chords):
        last = b
        while last + 1 < len(chords) and chords[last + 1] == chords[b]:
            last += 1
        root, notes = CHORDS[chords[b]]
        pad(notes, start + 6 * b * eighth, min(end, start + 6 * (last + 1) * eighth),
            level, bright)
        b = last + 1

    for b, name in enumerate(chords):
        root, notes = CHORDS[name]
        at = start + 6 * b * eighth
        if at >= end - 0.01:
            break
        if low:
            put(at, bass(root, min(6 * eighth, end - at) * 0.95), gain=low,
                send=0.08)
        if strings:
            for k, which in enumerate((1, 2, 3, 2, -1, 2)):
                if at + k * eighth < end - 0.01:
                    put(at + k * eighth, pluck(notes[which] + 12),
                        pan=0.35 if k % 2 else -0.35, gain=strings, send=0.35)


# ---------------------------------------------------------------------------
# the rain
# ---------------------------------------------------------------------------

t_all = np.arange(N) / SR
falling = (smooth(t_all / 1.5) * (1 - ramp(t_all, *RAIN_ENDS))
           * (1 - 0.3 * ramp(t_all, 28.0, 34.0)))     # softer under the leaves
gusts = signal.sosfilt(signal.butter(2, 0.4, "lowpass", fs=SR, output="sos"),
                       rng.standard_normal(N))
gusts = 1 + 0.25 * gusts / np.abs(gusts).max()
hiss = band(rng.standard_normal((N, 2)), 1200, 9000)
rumble = band(rng.standard_normal((N, 2)), 150, 600)
rain = (0.034 * hiss + 0.014 * rumble) * (falling * gusts)[:, None]
dry += rain
wet += 0.15 * rain

for at in rng.uniform(0.3, RAIN_ENDS[1], 780):
    if rng.uniform() < falling[int(at * SR)]:
        put(at, drop(rng.uniform(0.3, 0.6)), pan=rng.uniform(-0.9, 0.9),
            gain=rng.uniform(0.010, 0.040), send=0.25)

# ---------------------------------------------------------------------------
# the story
# ---------------------------------------------------------------------------

# asleep in the rain; a drop wakes it; it does not like the rain
pad(CHORDS["Bm"][1], 0.3, PLOP, 0.09, 0.2, attack=2.0)
put(4.9, drop(0.8), pan=-0.1, gain=0.22)
play(5.333, 8.0, 2, "F#5 . E5 . D5 . | B4 . . D5 . C#5", [], bells=0.15)

# plop. hiccup! a sprout
put(PLOP, drop(1.15), pan=-0.05, gain=0.55, send=0.4)
put(HICCUP, box(81, bright=1.5), gain=0.20, send=0.6)
put(HICCUP + 0.085, box(86, bright=1.5), pan=0.2, gain=0.22, send=0.6)
for k, m in enumerate((74, 78, 81, 86)):
    put(8.42 + 0.10 * k, pluck(m), pan=0.3, gain=0.13, send=0.4)
pad(CHORDS["G"][1], PLOP, 10.667, 0.10, 0.5)
pad(CHORDS["As"][1], 10.667, SHINE_1, 0.10, 0.6)
play(9.333, SHINE_1, 2, "D5 . E5 F#5 . . | E5 . F#5 G5 . A5", [], bells=0.16)

# a drop lands on the sprout, which wags
put(PLOP_SPROUT, drop(0.75), pan=0.3, gain=0.40, send=0.4)
t = np.arange(int(0.7 * SR)) / SR
wag = np.sin(TWO_PI * np.cumsum(392 * (1 + 0.07 * np.exp(-7.2 * t)
                                       * np.sin(23.4 * t))) / SR)
put(PLOP_SPROUT + 0.03, wag * np.exp(-t / 0.2) * smooth(t / 0.01), pan=0.3,
    gain=0.10, send=0.4)

# it shines, and the sprout grows
sweep(SHINE_1 - 0.8, 0.78, 0.035)
shine(SHINE_1, 74, 0.9)
play(SHINE_1, SHINE_2, 3.5,
     "A5 . F#5 D5 . F#5 | A5 . B5 A5 . . | G5 . E5 B4 . E5 | G5 A5 B5",
     ["D", "D", "Em", "A"], strings=0.05, low=0.15, level=0.12, bright=0.8)

# again: a sapling
sweep(SHINE_2 - 0.7, 0.68, 0.04)
shine(SHINE_2, 67, 1.0)
play(SHINE_2, SHINE_3, 5,
     "D6 . B5 G5 . B5 | D6 . E6 D6 . B5 | C#6 . A5 E5 . A5 |"
     "C#6 . D6 C#6 . A5 | B5 . F#5 A5 B5 C#6",
     ["G", "G", "A", "A", "Bm"], voice=0.055, strings=0.06, low=0.2,
     level=0.13, bright=0.9)

# and again: a tree
sweep(SHINE_3 - 0.7, 0.68, 0.045)
shine(SHINE_3, 74, 1.1)
play(SHINE_3, 33.6, 7.5,
     "D6 . A5 F#5 . A5 | D6 . E6 F#6 . D6 | B5 . G5 D5 . G5 |"
     "B5 . C#6 D6 . B5 | G5 . E5 B4 . E5 | A5 . C#6 E6 . C#6 |"
     "D6 . . A5 . F#5 | E5 . .",
     ["D", "D", "G", "G", "Em", "A", "D", "A"], voice=0.08, strings=0.08,
     low=0.27, above=0.04, level=0.14, bright=1.0)

# it is worn out, and it still rains. Then: no rain on its head. A drop from
# a leaf. It looks up
pad(CHORDS["Bm"][1], 33.6, PLOP_LEAF, 0.08, 0.3, attack=1.0)
play(34.3, 36.7, 2, "F#5 . . E5 . . | D5 . . B4 . .", [], bells=0.12)
put(PLOP_LEAF, drop(0.95), pan=-0.05, gain=0.45, send=0.4)
pad(CHORDS["G"][1], PLOP_LEAF, 38.2, 0.09, 0.5)
pad(CHORDS["As"][1], 38.2, SHINE_4, 0.11, 0.8)
play(37.2, 39.6, 2, "D5 . F#5 . A5 . | . B5 . . D6 .", [], bells=0.16)
for k, m in enumerate((69, 73, 76, 79, 81, 85, 88)):
    put(39.33 + 0.09 * k, pluck(m), pan=-0.4 + 0.13 * k, gain=0.07 + 0.01 * k,
        send=0.4)

# so it shines as it never has: the tree blossoms, its friends wake up, the
# rain stops, the moon comes out
sweep(SHINE_4 - 1.0, 0.98, 0.06)
shine(SHINE_4, 74, 1.5)
shine(SHINE_4 + 0.02, 62, 0.8)
play(SHINE_4, 52.0, 9,
     "D6 . A5 F#5 . A5 | D6 . E6 F#6 . D6 | B5 . G5 D5 . G5 |"
     "C#6 . A5 E5 . A5 | D6 . F#6 A6 . F#6 | G6 . . F#6 . D6 |"
     "E6 . . D6 . B5 | A5 . . C#6 . E6 | D6 . . . . .",
     ["D", "D/F#", "G", "A", "Bm", "G", "Em", "As", "D"], voice=0.095,
     strings=0.09, low=0.30, above=0.05, level=0.16, bright=1.1)

# blossoms open
for at, root in ((40.7, 62), (42.05, 66), (43.4, 67), (44.7, 69)):
    for k, step in enumerate((0, 2, 4, 7, 9, 12, 14, 16, 19)):
        put(at + 0.055 * k, pluck(root + step + 12, ring=0.8),
            pan=-0.6 + 0.15 * k, gain=0.045, send=0.6)

# the friends, one after the other (see awake_of in scribbles/tree.qbl)
for k, m in enumerate((81, 83, 86, 88, 90, 93, 95, 98, 102)):
    u = np.linspace(0, 1, 2001)
    at = WAKE[0] + (WAKE[1] - WAKE[0]) * u[np.searchsorted(
        smooth(u), (0.85 * k + 0.35) / 9.0)]
    put(at, drop(0.55), pan=0.5 - 0.1 * k, gain=0.10, send=0.4)
    put(at + 0.06, box(m, bright=1.4), pan=0.5 - 0.1 * k, gain=0.10, send=0.7)

# stars
for at in rng.uniform(46.0, 58.5, 46):
    m = rng.choice((98, 100, 102, 105, 107, 110))
    put(at, box(m, ring=0.7, bright=0.6), pan=rng.uniform(-0.9, 0.9),
        gain=0.028 * ramp(at, 45.5, 50.0), send=0.9)

# everybody falls asleep
play(52.0, 57.333, 4,
     "B5 . G5 B5 . D6 | A5 . . F#5 . . | G5 . E5 G5 . B5 | G5 . . E5 . .",
     ["G/D", "D", "G", "Gm"], voice=0.06, strings=0.045, low=0.2,
     level=0.12, bright=0.6)
pad(CHORDS["D9"][1], 57.333, 60.5, 0.12, 0.5)
put(57.333, bass(38, 2.4), gain=0.2, send=0.08)
for at, m, gain in ((57.34, 78, 0.16), (57.95, 74, 0.13), (58.6, 81, 0.10),
                    (59.3, 86, 0.07)):
    put(at, box(m, ring=1.4), pan=0.15, gain=gain, send=0.6)

# ---------------------------------------------------------------------------
# a room around it, and out
# ---------------------------------------------------------------------------

t = np.arange(int(2.6 * SR)) / SR
room = rng.standard_normal((len(t), 2)) * np.exp(-t / 0.5)[:, None]
room = signal.sosfilt(signal.butter(2, 6500, "lowpass", fs=SR, output="sos"),
                      room, axis=0)
room[:int(0.012 * SR)] = 0
room /= np.sqrt((room ** 2).sum(axis=0))
echo = np.stack([signal.fftconvolve(wet[:, c], room[:, c])[:N] for c in (0, 1)],
                axis=1)

out = dry + 0.8 * echo
out *= (smooth(t_all / 1.2) * (1 - ramp(t_all, 58.2, 59.9)))[:, None]
out *= 0.89 / np.abs(out).max()

if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else "soundtrack.wav"
    wavfile.write(path, SR, (out * 32767).astype(np.int16))
    loud = [20 * np.log10(np.sqrt((out[i * 5 * SR:(i + 1) * 5 * SR] ** 2).mean())
                          + 1e-9) for i in range(12)]
    print("wrote", path, "- level every five seconds (dB):",
          " ".join("%.0f" % v for v in loud))
