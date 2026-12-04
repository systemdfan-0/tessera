#!/usr/bin/env python3
"""Synthesize Tessera's UI sounds from scratch (stdlib only, deterministic).

Usage: python3 tools/make-sounds.py   (writes data/sounds/*.wav)
Released under CC0.
"""
import math
import os
import random
import struct
import wave

SR = 48000
PEAK = 10 ** (-6 / 20)  # -6 dBFS
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "sounds")


def buf(dur):
    return [0.0] * int(SR * dur)


def bell(out, t0, freq, dur, amp=1.0, ratio=3.5, index=1.6, detune=0.002,
         attack=0.003, decay=0.12, glide=1.0):
    """Soft FM bell: two slightly detuned carriers, decaying modulation index."""
    n0 = int(t0 * SR)
    n = int(dur * SR)
    for i in range(n):
        if n0 + i >= len(out):
            break
        t = i / SR
        env = (1 - math.exp(-t / attack)) * math.exp(-t / decay)
        f = freq * (1 + (glide - 1) * min(1.0, t / dur))
        idx = index * math.exp(-t / (decay * 0.5))
        mod = idx * math.sin(2 * math.pi * f * ratio * t)
        s = 0.0
        for d, w in ((1 - detune, 0.5), (1 + detune, 0.5)):
            s += w * math.sin(2 * math.pi * f * d * t + mod)
        # quiet octave partial for glassiness
        s += 0.15 * math.sin(2 * math.pi * f * 2 * t) * math.exp(-t / (decay * 0.4))
        out[n0 + i] += amp * env * s


def noise_sweep(out, t0, dur, f0, f1, amp, rng, peak_at=0.5):
    """Airy whoosh: noise through a swept two-pole low-pass, rumble removed."""
    n0 = int(t0 * SR)
    n = int(dur * SR)
    lp1 = lp2 = 0.0
    prev = 0.0
    for i in range(n):
        if n0 + i >= len(out):
            break
        x = i / n
        f = f0 * (f1 / f0) ** x
        a = 1 - math.exp(-2 * math.pi * f / SR)
        w = rng.uniform(-1, 1)
        lp1 += a * (w - lp1)
        lp2 += a * (lp1 - lp2)
        band = lp2 - prev
        prev += 0.02 * (lp2 - prev)
        if x < peak_at:
            env = math.sin(math.pi / 2 * x / peak_at)
        else:
            env = math.cos(math.pi / 2 * (x - peak_at) / (1 - peak_at))
        out[n0 + i] += amp * env * env * band * 3.0


def pluck(out, t0, freq, dur, amp=1.0, decay=0.05):
    """Short soft pluck: sine + quiet 2nd partial, very fast decay."""
    n0 = int(t0 * SR)
    for i in range(int(dur * SR)):
        if n0 + i >= len(out):
            break
        t = i / SR
        env = (1 - math.exp(-t / 0.0015)) * math.exp(-t / decay)
        s = math.sin(2 * math.pi * freq * t) + \
            0.35 * math.sin(2 * math.pi * freq * 2.01 * t) * math.exp(-t / (decay * 0.5))
        out[n0 + i] += amp * env * s


def reverb(x, mix=0.25, delays=(0.0297, 0.0371, 0.0411, 0.0437), fb=0.55, damp=0.35):
    """Simple Schroeder-style reverb: parallel damped feedback combs + one allpass."""
    n = len(x)
    wet = [0.0] * n
    for k, d in enumerate(delays):
        L = int(d * SR)
        line = [0.0] * L
        lp = 0.0
        idx = 0
        g = fb * (1 - 0.03 * k)
        for i in range(n):
            y = line[idx]
            lp = y * (1 - damp) + lp * damp
            line[idx] = x[i] + g * lp
            idx = (idx + 1) % L
            wet[i] += y * 0.25
    L = int(0.0053 * SR)
    line = [0.0] * L
    idx = 0
    for i in range(n):
        d = line[idx]
        v = wet[i] + 0.5 * d
        line[idx] = v
        wet[i] = d - 0.5 * v
        idx = (idx + 1) % L
    return [x[i] * (1 - mix * 0.5) + wet[i] * mix * 2 for i in range(n)]


def _fade(x, nf):
    for i in range(nf):
        g = 0.5 - 0.5 * math.cos(math.pi * i / nf)
        x[i] *= g
        x[-1 - i] *= g


def finish(x, fade=0.004):
    nf = int(fade * SR)
    mean = sum(x) / len(x)
    x = [v - mean for v in x]
    _fade(x, nf)
    mean = sum(x) / len(x)  # fades shift the mean slightly; remove again
    x = [v - mean for v in x]
    _fade(x, nf)
    pk = max(abs(v) for v in x)
    return [v * PEAK / pk for v in x]


def save(name, x):
    path = os.path.join(OUT, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(round(v * 32767))) for v in x))


def start_open():
    x = buf(0.45)
    # rising three-note arpeggio E5 - A5 - C#6, staggered
    bell(x, 0.000, 659.25, 0.30, 0.8, decay=0.09)
    bell(x, 0.075, 880.00, 0.28, 0.8, decay=0.09)
    bell(x, 0.150, 1108.7, 0.28, 1.0, decay=0.10)
    return finish(reverb(x, mix=0.30, fb=0.6))


def launch():
    rng = random.Random(1)
    x = buf(0.35)
    noise_sweep(x, 0.0, 0.26, 500, 6500, 0.55, rng, peak_at=0.55)
    bell(x, 0.13, 1318.5, 0.22, 0.7, decay=0.07, index=1.2)
    bell(x, 0.13, 1975.5, 0.18, 0.2, decay=0.05, index=0.8)
    return finish(reverb(x, mix=0.22, fb=0.5))


def click():
    x = buf(0.06)
    bell(x, 0.0, 2400.0, 0.05, 0.8, ratio=2.76, index=1.0, decay=0.010, attack=0.0008)
    bell(x, 0.0, 1200.0, 0.05, 0.4, decay=0.012, attack=0.0008, index=0.3)
    return finish(reverb(x, mix=0.10, delays=(0.0053, 0.0071, 0.0089, 0.0101), fb=0.4),
                  fade=0.003)


def apps():
    rng = random.Random(2)
    x = buf(0.25)
    # downward glassy glide + descending airy swish
    bell(x, 0.0, 1568.0, 0.20, 0.6, decay=0.06, index=0.9, glide=0.6)
    bell(x, 0.0, 2352.0, 0.15, 0.15, decay=0.04, index=0.5, glide=0.6)
    noise_sweep(x, 0.0, 0.20, 5000, 700, 0.35, rng, peak_at=0.25)
    return finish(reverb(x, mix=0.22, fb=0.5))


def edit():
    x = buf(0.20)
    pluck(x, 0.000, 784.0, 0.12, 0.8, decay=0.040)
    pluck(x, 0.070, 1046.5, 0.13, 0.9, decay=0.045)
    bell(x, 0.070, 2093.0, 0.10, 0.12, decay=0.03, index=0.5)
    return finish(reverb(x, mix=0.22, fb=0.5))


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (("start-open.wav", start_open), ("launch.wav", launch),
                     ("click.wav", click), ("apps.wav", apps), ("edit.wav", edit)):
        save(name, fn())
        print("wrote", name)


if __name__ == "__main__":
    main()
