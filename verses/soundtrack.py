#!/usr/bin/env python3
"""Ambient score for "verses", synthesised from scratch and timed to film.c.

usage: python3 soundtrack.py out.wav
"""
import sys
import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
DUR = 60.0
N = int(SR * DUR)
t_all = np.arange(N) / SR
rng = np.random.default_rng(7)

# picture cues (seconds), mirrored from film.c
CUTS = [6.5, 17.5, 29.5, 41.0]
COLLAPSE, IMPACT = 52.3, 55.0
TITLE, CREDIT = 1.6, 56.0
FADE_START, FADE_END = 58.4, 59.9


def hz(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def smooth(x):
    x = np.clip(x, 0.0, 1.0)
    return x * x * (3 - 2 * x)


# (start, end, chord as MIDI notes, brightness)
SECTIONS = [
    (0.0, 6.5, [50, 57, 64, 69], 0.5),           # pearl ring: open D
    (6.5, 17.5, [47, 54, 57, 61, 62], 0.6),      # drift: B minor 9
    (17.5, 29.5, [43, 50, 54, 59, 61], 0.9),     # bloom: G maj7 #11
    (29.5, 41.0, [40, 47, 55, 62, 66], 0.7),     # flow: E minor 9
    (41.0, IMPACT, [45, 52, 62, 64, 71], 1.0),   # orbit: A sus
    (IMPACT, 60.0, [38, 45, 54, 61, 64, 69], 0.6),  # coda: D maj 9
]

dry = np.zeros((N, 2))
wet_send = np.zeros((N, 2))


def add(buf, start, sig, pan=0.0, gain=1.0):
    """mix a mono or stereo signal in at `start` seconds, equal-power pan"""
    i0 = int(start * SR)
    if i0 >= N:
        return
    if sig.ndim == 1:
        l = np.cos((pan + 1) * np.pi / 4)
        r = np.sin((pan + 1) * np.pi / 4)
        sig = np.stack([sig * l, sig * r], axis=1)
    if i0 < 0:
        sig = sig[-i0:]
        i0 = 0
    n = min(len(sig), N - i0)
    buf[i0:i0 + n] += gain * sig[:n]


# ---------------------------------------------------------------- pads
def pad_section(start, end, chord, bright, attack=2.2, release=2.5):
    t0 = max(0.0, start - 1.0)
    t1 = min(DUR, end + release)
    n = int((t1 - t0) * SR)
    tt = np.arange(n) / SR + t0
    env = smooth((tt - (start - 1.0)) / attack) * (1 - smooth((tt - end) / release))
    out = np.zeros((n, 2))
    for ni, m in enumerate(chord):
        f = hz(m)
        for v, cents in enumerate((-7.0, 0.0, 7.0)):
            fv = f * 2 ** (cents / 1200)
            sig = np.zeros(n)
            npart = 9
            for k in range(1, npart + 1):
                if fv * k > 9000:
                    break
                amp = (1.0 / k) * np.exp(-(k - 1) / (1.5 + 4.0 * bright))
                sig += amp * np.sin(2 * np.pi * fv * k * tt + rng.uniform(0, 2 * np.pi))
            lfo = 0.75 + 0.25 * np.sin(2 * np.pi * rng.uniform(0.07, 0.2) * tt
                                       + rng.uniform(0, 2 * np.pi))
            pan = np.clip((ni / max(1, len(chord) - 1)) * 1.2 - 0.6
                          + (v - 1) * 0.25, -0.9, 0.9)
            l = np.cos((pan + 1) * np.pi / 4)
            r = np.sin((pan + 1) * np.pi / 4)
            # lower notes a bit louder, highest ones softer
            g = 0.7 if m < 50 else (0.7 if m < 62 else 0.5)
            out[:, 0] += g * l * sig * lfo
            out[:, 1] += g * r * sig * lfo
    out *= env[:, None] * 0.035
    return t0, out


for (s, e, chord, b) in SECTIONS:
    t0, sig = pad_section(s, e, chord, b, attack=(3.5 if s == 0 else 2.2))
    add(dry, t0, sig, gain=0.8)
    add(wet_send, t0, sig, gain=0.6)

# sub bass on the root
for (s, e, chord, b) in SECTIONS[1:]:
    root = chord[0]
    while root > 45:
        root -= 12
    t0 = s - 0.5
    n = int((min(DUR, e + 2.0) - t0) * SR)
    tt = np.arange(n) / SR
    env = smooth(tt / 2.0) * (1 - smooth((tt - (e - t0)) / 2.0))
    sub = np.sin(2 * np.pi * hz(root) * tt) * env * 0.035
    add(dry, t0, sub)


# ---------------------------------------------------------------- bells
def bell(m, dur=2.5, bright=1.0):
    n = int(dur * SR)
    tt = np.arange(n) / SR
    f = hz(m)
    att = np.minimum(tt / 0.004, 1.0)
    sig = (np.sin(2 * np.pi * f * tt) * np.exp(-tt / 0.9)
           + 0.35 * bright * np.sin(2 * np.pi * f * 2.76 * tt) * np.exp(-tt / 0.35)
           + 0.15 * bright * np.sin(2 * np.pi * f * 5.40 * tt) * np.exp(-tt / 0.15)
           + 0.20 * np.sin(2 * np.pi * f * 2.0 * tt) * np.exp(-tt / 0.6))
    return sig * att


# title chime and credit chime
for i, m in enumerate([74, 81, 88]):
    add(dry, TITLE + i * 0.09, bell(m, 4.0), pan=-0.3 + 0.3 * i, gain=0.05)
    add(wet_send, TITLE + i * 0.09, bell(m, 4.0), pan=-0.3 + 0.3 * i, gain=0.07)
for i, m in enumerate([69, 76, 81, 85]):
    add(dry, CREDIT + i * 0.11, bell(m, 4.0), pan=0.3 - 0.2 * i, gain=0.045)
    add(wet_send, CREDIT + i * 0.11, bell(m, 4.0), pan=0.3 - 0.2 * i, gain=0.07)

# arpeggios: 90 bpm eighths, sixteenths in the last section, then the rush
BEAT = 60.0 / 90.0
for si, (s, e, chord, b) in enumerate(SECTIONS[1:5], start=1):
    tones = sorted(set([m + 12 for m in chord if m + 12 >= 62] +
                       [m + 24 for m in chord if m + 24 <= 86]))
    step = BEAT / 2 if si < 4 else BEAT / 4
    t = s + 0.6
    k = 0
    pattern = [0, 2, 1, 3, 2, 4, 3, 1]
    while t < (e if si < 4 else COLLAPSE):
        if si == 3 and k % 4 == 3:      # flow: breathe, leave gaps
            t += step
            k += 1
            continue
        m = tones[pattern[k % len(pattern)] % len(tones)]
        if si == 4 and (k // 16) % 2 == 1:
            m = tones[(pattern[k % len(pattern)] + 2) % len(tones)]
        vel = 0.6 + 0.4 * rng.random()
        # fade in at the start of the section, swell inside it
        ramp = smooth((t - s) / 3.0) * (0.7 + 0.3 * smooth((t - s) / (e - s)))
        pan = 0.5 * np.sin(k * 1.3)
        g = 0.030 * vel * ramp * (0.8 if si == 4 else 1.0)
        add(dry, t + rng.normal(0, 0.006), bell(m, 2.0, b), pan=pan, gain=g)
        add(wet_send, t, bell(m, 2.0, b), pan=-pan, gain=g * 1.6)
        t += step
        k += 1

# collapse: the arpeggio accelerates and climbs into the point
chord = SECTIONS[4][2]
tones = sorted([m + 12 for m in chord] + [m + 24 for m in chord])
t = COLLAPSE
k = 0
while t < IMPACT - 0.03:
    c = (t - COLLAPSE) / (IMPACT - COLLAPSE)
    step = (BEAT / 4) * (1 - 0.8 * c)
    m = tones[min(len(tones) - 1, int(c * len(tones) * 0.999 + (k % 3)))]
    g = 0.03 * (0.8 + 0.8 * c)
    add(dry, t, bell(m, 1.0, 1.2), pan=0.6 * np.sin(k * 2.1), gain=g)
    add(wet_send, t, bell(m, 1.0, 1.2), pan=0.0, gain=g)
    t += step
    k += 1


# ---------------------------------------------------------------- noise fx
def filtered_noise(n, lo, hi, order=2):
    sos = signal.butter(order, [lo, hi], btype="band", fs=SR, output="sos")
    return signal.sosfilt(sos, rng.standard_normal(n))


# swell into each dissolve, soft thump on the cut
for c in CUTS:
    n = int(2.4 * SR)
    tt = np.arange(n) / SR
    rise = (tt / 1.8) ** 3
    env = np.where(tt < 1.8, rise, np.exp(-(tt - 1.8) / 0.25))
    sw = np.stack([filtered_noise(n, 900, 7000), filtered_noise(n, 900, 7000)], 1)
    sw *= env[:, None] * 0.010
    add(dry, c - 1.8, sw)
    add(wet_send, c - 1.8, sw, gain=1.5)

    n = int(1.5 * SR)
    tt = np.arange(n) / SR
    f = 52 * np.exp(-tt / 0.5) + 34
    thump = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt / 0.45) * 0.10
    thump *= np.minimum(tt / 0.01, 1)
    add(dry, c, thump)

# collapse riser
n = int((IMPACT - COLLAPSE) * SR)
tt = np.arange(n) / SR
c = tt / (IMPACT - COLLAPSE)
noise = np.stack([filtered_noise(n, 2000, 12000), filtered_noise(n, 2000, 12000)], 1)
riser = noise * (c ** 2.5)[:, None] * 0.03
f = hz(57) * 2 ** (2.0 * c ** 1.6)
tone = np.sin(2 * np.pi * np.cumsum(f) / SR) + 0.5 * np.sin(2 * np.pi * np.cumsum(2 * f) / SR)
trem = 0.6 + 0.4 * np.sin(2 * np.pi * np.cumsum(4 + 22 * c ** 2) / SR)
riser += (tone * trem * c ** 2 * 0.02)[:, None]
riser[-int(0.01 * SR):] *= np.linspace(1, 0, int(0.01 * SR))[:, None]
add(dry, COLLAPSE, riser)
add(wet_send, COLLAPSE, riser, gain=0.8)

# impact: boom, burst and shimmer
n = int(4.0 * SR)
tt = np.arange(n) / SR
f = 70 * np.exp(-tt / 0.35) + 30
boom = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt / 1.1) * 0.30
boom *= np.minimum(tt / 0.003, 1)
add(dry, IMPACT, boom)
burst_n = int(0.8 * SR)
bt = np.arange(burst_n) / SR
sos = signal.butter(2, 2500, btype="low", fs=SR, output="sos")
burst = signal.sosfilt(sos, rng.standard_normal(burst_n)) * np.exp(-bt / 0.12) * 0.12
add(dry, IMPACT, burst)
add(wet_send, IMPACT, burst, gain=1.5)
for i, m in enumerate([86, 93, 98, 102]):
    add(wet_send, IMPACT + 0.02 * i, bell(m, 5.0), pan=-0.6 + 0.4 * i, gain=0.05)
    add(dry, IMPACT + 0.02 * i, bell(m, 5.0), pan=-0.6 + 0.4 * i, gain=0.025)

# ---------------------------------------------------------------- reverb
ir_len = int(4.5 * SR)
it = np.arange(ir_len) / SR
ir = np.zeros((ir_len, 2))
for ch in range(2):
    nz = rng.standard_normal(ir_len)
    dark = signal.sosfilt(signal.butter(1, 1800, btype="low", fs=SR, output="sos"), nz)
    mixk = np.exp(-it / 0.8)               # the tail gets darker as it decays
    ir[:, ch] = (mixk * nz + (1 - mixk) * dark * 2.0) * np.exp(-it / 0.62)
predelay = int(0.03 * SR)
ir = np.concatenate([np.zeros((predelay, 2)), ir])[:ir_len]
ir /= np.sqrt(np.sum(ir ** 2, axis=0))
wet = np.stack([signal.fftconvolve(wet_send[:, ch], ir[:, ch])[:N] for ch in range(2)], 1)

mix = dry + 0.55 * wet
mix = signal.sosfilt(signal.butter(2, 28, btype="high", fs=SR, output="sos"), mix, axis=0)

# ---------------------------------------------------------------- master
mix *= (smooth(t_all / 0.6) * (1 - smooth((t_all - FADE_START) / (FADE_END - FADE_START))))[:, None]
mix -= mix.mean(axis=0)
peak = np.max(np.abs(mix))
mix = mix / peak * 0.95
mix = np.tanh(mix * 1.15) / np.tanh(1.15)
mix *= 0.89  # about -1 dBFS

wavfile.write(sys.argv[1] if len(sys.argv) > 1 else "soundtrack.wav", SR,
              mix.astype(np.float32))
print("wrote", len(mix) / SR, "s, peak", np.max(np.abs(mix)))
