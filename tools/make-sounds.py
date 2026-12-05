#!/usr/bin/env python3
"""Synthesize Tessera's UI sounds from scratch (numpy, deterministic, stereo).

Usage: python3 tools/make-sounds.py   (writes data/sounds/*.wav)
Released under CC0.
"""
import os
import wave
import numpy as np

SR = 48000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "sounds")


def buf(dur):
    """Allocate a stereo float64 buffer [samples, 2]."""
    return np.zeros((int(SR * dur), 2), dtype=np.float64)


def pink_noise(n, rng):
    """Voss-McCartney-style 7-pole pink noise, normalized to ~unit std."""
    white = rng.standard_normal(n)
    b = np.zeros(7)
    out = np.empty(n, dtype=np.float64)
    c = np.array([0.99886, 0.99332, 0.96900, 0.86650, 0.55000, -0.7616])
    w_c = np.array([0.0555179, 0.0750759, 0.1538520, 0.3104856, 0.5329522, -0.0168980])
    b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0
    for i in range(n):
        w = white[i]
        b0 = c[0] * b0 + w * w_c[0]
        b1 = c[1] * b1 + w * w_c[1]
        b2 = c[2] * b2 + w * w_c[2]
        b3 = c[3] * b3 + w * w_c[3]
        b4 = c[4] * b4 + w * w_c[4]
        b5 = c[5] * b5 + w * w_c[5]
        out[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362
        b6 = w * 0.115926
    out -= np.mean(out)
    std = np.std(out)
    return out / (std if std > 1e-9 else 1.0)


def swept_biquad(sig, f0, f1, q=1.2, mode="bandpass"):
    """Time-varying RBJ biquad filter (bandpass or lowpass) with exponential sweep."""
    n = len(sig)
    t_norm = np.linspace(0.0, 1.0, n)
    freqs = f0 * (f1 / f0) ** t_norm
    w0 = 2.0 * np.pi * freqs / SR
    cos_w0 = np.cos(w0)
    alpha = np.sin(w0) / (2.0 * q)

    out = np.empty(n, dtype=np.float64)
    x1 = x2 = y1 = y2 = 0.0
    for i in range(n):
        a0 = 1.0 + alpha[i]
        a1 = -2.0 * cos_w0[i]
        a2 = 1.0 - alpha[i]
        if mode == "bandpass":
            b0 = alpha[i]
            b1 = 0.0
            b2 = -alpha[i]
        else:  # lowpass
            b0 = (1.0 - cos_w0[i]) * 0.5
            b1 = 1.0 - cos_w0[i]
            b2 = b0
        x0 = sig[i]
        y0 = (b0 * x0 + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0
        x2, x1 = x1, x0
        y2, y1 = y1, y0
        out[i] = y0
    return out


def add_stereo(out, t0, mono, pan=0.0, width_ms=0.0):
    """Mix a mono signal into stereo buffer with equal-power pan [-1..1] and subtle Haas."""
    n0 = int(t0 * SR)
    n = min(len(mono), len(out) - n0)
    if n <= 0:
        return
    angle = (pan + 1.0) * (np.pi / 4.0)
    gL, gR = np.cos(angle), np.sin(angle)
    out[n0:n0 + n, 0] += mono[:n] * gL
    if width_ms > 0.0:
        d = int(width_ms * 1e-3 * SR)
        if n0 + d < len(out):
            m = min(n, len(out) - (n0 + d))
            out[n0 + d:n0 + d + m, 1] += mono[:m] * gR
    else:
        out[n0:n0 + n, 1] += mono[:n] * gR


def bell(out, t0, freq, dur, amp=1.0, ratio=3.0, index=0.9, detune=0.0025,
         attack=0.004, decay=0.14, glide=1.0, pan=0.0, warm=0.25):
    """Warm stereo FM glass bell with soft harmonic body and smooth pitch glide."""
    n = int(dur * SR)
    t = np.arange(n, dtype=np.float64) / SR
    env = (1.0 - np.exp(-t / attack)) * np.exp(-t / decay)

    if glide != 1.0:
        # Exponential pitch glide via integrated phase
        k = np.log(glide) / dur
        f_inst = freq * np.exp(k * t)
        phase_base = 2.0 * np.pi * freq * (np.exp(k * t) - 1.0) / k
    else:
        f_inst = freq
        phase_base = 2.0 * np.pi * freq * t

    idx = index * np.exp(-t / (decay * 0.45))
    mod = idx * np.sin(phase_base * ratio)

    sL = 0.5 * np.sin(phase_base * (1.0 - detune) + mod) + 0.5 * np.sin(phase_base * (1.0 + detune) + mod)
    sR = 0.5 * np.sin(phase_base * (1.0 + detune * 1.15) + mod) + 0.5 * np.sin(phase_base * (1.0 - detune * 1.15) + mod)

    # Warmth (subtle sub-octave or fundamental reinforcement) + airy 2nd partial
    body = warm * np.sin(phase_base * 0.5) * np.exp(-t / (decay * 0.8))
    glass = 0.12 * np.sin(phase_base * 2.0) * np.exp(-t / (decay * 0.35))

    sigL = amp * env * (sL + body + glass)
    sigR = amp * env * (sR + body + glass)

    n0 = int(t0 * SR)
    m = min(n, len(out) - n0)
    if m > 0:
        angle = (pan + 1.0) * (np.pi / 4.0)
        gL, gR = np.cos(angle) * 1.4142, np.sin(angle) * 1.4142
        out[n0:n0 + m, 0] += sigL[:m] * gL
        out[n0:n0 + m, 1] += sigR[:m] * gR


def pluck(out, t0, freq, dur, amp=1.0, decay=0.055, pan=0.0):
    """Warm wooden/glassy pluck with damped 2nd & 3rd partials."""
    n = int(dur * SR)
    t = np.arange(n, dtype=np.float64) / SR
    env = (1.0 - np.exp(-t / 0.002)) * np.exp(-t / decay)
    s = (
        np.sin(2.0 * np.pi * freq * t)
        + 0.32 * np.sin(2.0 * np.pi * freq * 2.005 * t) * np.exp(-t / (decay * 0.45))
        + 0.10 * np.sin(2.0 * np.pi * freq * 3.01 * t) * np.exp(-t / (decay * 0.25))
    )
    add_stereo(out, t0, amp * env * s, pan=pan, width_ms=0.35)


def thump(out, t0, f_start, f_end, dur, amp=1.0, tau=0.008):
    """Tactile low-mid percussive body (pitch-swept sine)."""
    n = int(dur * SR)
    t = np.arange(n, dtype=np.float64) / SR
    k = np.log(f_end / f_start) / dur
    phase = 2.0 * np.pi * f_start * (np.exp(k * t) - 1.0) / k
    env = (1.0 - np.exp(-t / 0.0006)) * np.exp(-t / tau)
    sig = amp * env * np.sin(phase)
    add_stereo(out, t0, sig, pan=0.0, width_ms=0.0)


def air_sweep(out, t0, dur, f0, f1, amp, rng, peak_at=0.5, q=1.3, pan=0.0):
    """Velvety pink-noise sweep through a resonant biquad bandpass."""
    n = int(dur * SR)
    noise = pink_noise(n, rng)
    filtered = swept_biquad(noise, f0, f1, q=q, mode="bandpass")
    x = np.linspace(0.0, 1.0, n)
    env = np.where(
        x < peak_at,
        np.sin(0.5 * np.pi * x / max(peak_at, 1e-6)),
        np.cos(0.5 * np.pi * (x - peak_at) / max(1.0 - peak_at, 1e-6)),
    )
    env = np.maximum(env, 0.0) ** 1.7
    add_stereo(out, t0, amp * env * filtered, pan=pan, width_ms=0.8)


def stereo_reverb(x, mix=0.22, fb=0.58, damp=0.45, predelay_ms=8.0):
    """8-line stereo Householder FDN reverb with damping and early reflections."""
    n = len(x)
    mono_in = 0.5 * (x[:, 0] + x[:, 1])

    # Subtle early reflections
    early = np.zeros_like(x)
    for d_ms, g, ch in ((5.3, 0.28, 0), (8.7, 0.22, 1), (13.1, 0.16, 0), (17.9, 0.13, 1)):
        d = int(d_ms * 1e-3 * SR)
        if d < n:
            early[d:, ch] += mono_in[:-d] * g

    # Pre-delay
    pd = int(predelay_ms * 1e-3 * SR)
    src = np.zeros(n, dtype=np.float64)
    if pd < n:
        src[pd:] = mono_in[:-pd]

    # 8 coprime delay lengths (~19ms to ~43ms)
    delays = [919, 1087, 1259, 1433, 1597, 1759, 1931, 2089]
    k = len(delays)
    lines = [np.zeros(L, dtype=np.float64) for L in delays]
    idxs = [0] * k
    lp = np.zeros(k, dtype=np.float64)
    wet = np.zeros((n, 2), dtype=np.float64)

    g_fb = fb
    one_minus_damp = 1.0 - damp
    two_over_k = 2.0 / k

    for i in range(n):
        inp = src[i] * 0.25
        v = np.empty(k, dtype=np.float64)
        for j in range(k):
            y = lines[j][idxs[j]]
            lp[j] = y * one_minus_damp + lp[j] * damp
            v[j] = lp[j]
        # Householder reflection matrix: lossless, high-density mixing
        s_sum = np.sum(v) * two_over_k
        fb_vec = (v - s_sum) * g_fb
        for j in range(k):
            lines[j][idxs[j]] = inp + fb_vec[j]
            idxs[j] = (idxs[j] + 1) % delays[j]
        wet[i, 0] = (v[0] + v[2] + v[4] + v[6]) * 0.35
        wet[i, 1] = (v[1] + v[3] + v[5] + v[7]) * 0.35

    wet += early * 0.45
    return x * (1.0 - mix * 0.35) + wet * mix


def finish(x, target_db=-6.0, fade_in=0.002, fade_out=0.015, drive=1.15):
    """Remove DC, warm-saturate gently, apply smooth fades, normalize to target dBFS."""
    x = x - np.mean(x, axis=0, keepdims=True)
    # Gentle soft saturation for warmth & peak control
    x = np.tanh(x * drive) / drive

    n = len(x)
    n_in = min(int(fade_in * SR), n // 4)
    n_out = min(int(fade_out * SR), n // 2)
    if n_in > 0:
        g_in = 0.5 - 0.5 * np.cos(np.pi * np.arange(n_in) / n_in)
        x[:n_in] *= g_in[:, None]
    if n_out > 0:
        g_out = 0.5 + 0.5 * np.cos(np.pi * np.arange(n_out) / n_out)
        x[-n_out:] *= g_out[:, None]

    x = x - np.mean(x, axis=0, keepdims=True)
    pk = np.max(np.abs(x))
    target = 10.0 ** (target_db / 20.0)
    if pk > 1e-9:
        x = x * (target / pk)
    return np.clip(x, -1.0, 1.0)


def save(name, x):
    path = os.path.join(OUT, name)
    pcm = np.round(x * 32767.0).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def start_open():
    # Rising E5 - A5 - C#6 glass chime with warm A4 undertone and full stereo tail
    x = buf(0.75)
    bell(x, 0.000, 440.00, 0.40, amp=0.22, decay=0.14, index=0.4, pan=0.0, warm=0.0)
    bell(x, 0.000, 659.25, 0.36, amp=0.72, decay=0.10, index=0.85, pan=-0.22)
    bell(x, 0.075, 880.00, 0.36, amp=0.78, decay=0.10, index=0.85, pan=0.0)
    bell(x, 0.150, 1108.73, 0.42, amp=0.95, decay=0.12, index=0.90, pan=0.22)
    return finish(stereo_reverb(x, mix=0.26, fb=0.60, damp=0.48), target_db=-6.0, fade_out=0.025)


def launch():
    # Subtle silky rising air sweep blooming into a warm two-voice glass confirmation
    rng = np.random.default_rng(1)
    x = buf(0.55)
    air_sweep(x, 0.00, 0.27, 420, 3200, amp=0.32, rng=rng, peak_at=0.58, q=0.95)
    bell(x, 0.120, 659.25, 0.30, amp=0.30, decay=0.09, index=0.4, attack=0.008, warm=0.0)
    bell(x, 0.120, 1318.51, 0.34, amp=0.85, decay=0.09, index=0.85, attack=0.007, pan=-0.12)
    bell(x, 0.128, 1975.53, 0.28, amp=0.32, decay=0.07, index=0.60, attack=0.007, pan=0.18, warm=0.0)
    return finish(stereo_reverb(x, mix=0.22, fb=0.54, damp=0.50), target_db=-6.0, fade_out=0.020)


def click():
    # Tactile ceramic/wood tap: low-mid thump + soft damped modal tap + micro air transient
    rng = np.random.default_rng(3)
    x = buf(0.11)
    thump(x, 0.000, 360.0, 115.0, dur=0.022, amp=0.85, tau=0.0065)
    bell(x, 0.000, 1180.0, 0.045, amp=0.45, ratio=2.41, index=0.55,
         decay=0.009, attack=0.0007, warm=0.0)
    air_sweep(x, 0.000, 0.012, 1800, 3400, amp=0.35, rng=rng, peak_at=0.25, q=1.1)
    return finish(stereo_reverb(x, mix=0.09, fb=0.32, damp=0.65, predelay_ms=3.0),
                  target_db=-10.0, fade_in=0.0005, fade_out=0.010, drive=1.25)


def apps():
    # Subtle downward air swish + smooth descending glassy glide
    rng = np.random.default_rng(2)
    x = buf(0.42)
    air_sweep(x, 0.00, 0.24, 2800, 420, amp=0.28, rng=rng, peak_at=0.28, q=0.95)
    bell(x, 0.00, 1318.51, 0.26, amp=0.75, decay=0.075, index=0.65, glide=0.66, attack=0.005, pan=-0.1)
    bell(x, 0.00, 1975.53, 0.20, amp=0.22, decay=0.050, index=0.40, glide=0.66, attack=0.005, pan=0.15, warm=0.0)
    return finish(stereo_reverb(x, mix=0.22, fb=0.52, damp=0.52), target_db=-7.0, fade_out=0.020)


def edit():
    # Warm two-note ascending pluck (G5 -> C6) with gentle octave shimmer
    x = buf(0.32)
    pluck(x, 0.000, 783.99, 0.14, amp=0.78, decay=0.045, pan=-0.12)
    pluck(x, 0.068, 1046.50, 0.18, amp=0.90, decay=0.055, pan=0.12)
    bell(x, 0.068, 2093.00, 0.14, amp=0.12, decay=0.035, index=0.40, attack=0.004, pan=0.15, warm=0.0)
    return finish(stereo_reverb(x, mix=0.22, fb=0.50, damp=0.50), target_db=-8.0, fade_out=0.018)


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (("start-open.wav", start_open), ("launch.wav", launch),
                     ("click.wav", click), ("apps.wav", apps), ("edit.wav", edit)):
        save(name, fn())
        print("wrote", name)


if __name__ == "__main__":
    main()
