#!/usr/bin/env python3
"""
Synthesizes Ascension's custom 44.1 kHz 16-bit WAV audio library into Saved/GeneratedAssets/Audio/.
Uses layered FM metallic synthesis, filtered noise sweeps, sub-bass pitch envelopes, soft-clipping
mastering, and zero-crossing crossfades on seamless loops.
"""

import math
import os
import random
import struct
import wave
from array import array

SAMPLE_RATE = 44100
TWO_PI = 2.0 * math.pi


def clamp(v: float, lo: float, hi: float) -> float:
    return lo if v < lo else (hi if v > hi else v)


def soft_limit_and_normalize(samples, target_peak: float = 0.86):
    """Applies smooth tanh saturation and normalizes to non-clipping headroom."""
    n = len(samples)
    if n == 0:
        return samples
    out = [math.tanh(s * 1.15) for s in samples]
    peak = max(abs(s) for s in out)
    if peak > 1e-6:
        gain = min(target_peak / peak, 2.8)
        out = [clamp(s * gain, -0.98, 0.98) for s in out]
    return out


def apply_fade(samples, fade_in_s: float = 0.004, fade_out_s: float = 0.025):
    n = len(samples)
    fi = min(int(fade_in_s * SAMPLE_RATE), n // 2)
    fo = min(int(fade_out_s * SAMPLE_RATE), n // 2)
    for i in range(fi):
        samples[i] *= (i / max(1, fi))
    for i in range(fo):
        idx = n - 1 - i
        samples[idx] *= (i / max(1, fo))
    return samples


def make_seamless_loop(samples, crossfade_s: float = 0.12):
    """Crossfades the tail into the head so loops have zero click or seam."""
    n = len(samples)
    cf = min(int(crossfade_s * SAMPLE_RATE), n // 4)
    if cf <= 4:
        return samples
    body_len = n - cf
    out = list(samples[:body_len])
    for i in range(cf):
        alpha = i / float(cf)
        # Equal-power crossfade
        w_head = math.sin(alpha * math.pi * 0.5)
        w_tail = math.cos(alpha * math.pi * 0.5)
        out[i] = out[i] * w_head + samples[body_len + i] * w_tail
    return out


def lowpass_1pole(samples, cutoff_hz: float):
    rc = 1.0 / (TWO_PI * max(20.0, cutoff_hz))
    dt = 1.0 / SAMPLE_RATE
    alpha = dt / (rc + dt)
    out = [0.0] * len(samples)
    prev = 0.0
    for i, x in enumerate(samples):
        prev = prev + alpha * (x - prev)
        out[i] = prev
    return out


def highpass_1pole(samples, cutoff_hz: float):
    lp = lowpass_1pole(samples, cutoff_hz)
    return [x - l for x, l in zip(samples, lp)]


def bandpass(samples, low_hz: float, high_hz: float):
    return lowpass_1pole(highpass_1pole(samples, low_hz), high_hz)


def write_wav_mono(filepath: str, samples, peak: float = 0.86, is_loop: bool = False):
    if is_loop:
        samples = make_seamless_loop(samples, 0.14)
    else:
        samples = apply_fade(samples, 0.002, 0.025)
    samples = soft_limit_and_normalize(samples, peak)
    pcm = array("h", (int(clamp(s, -0.99, 0.99) * 32767.0) for s in samples))
    with wave.open(filepath, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(pcm.tobytes())


def write_wav_stereo(filepath: str, left, right, peak: float = 0.86, is_loop: bool = False):
    if is_loop:
        left = make_seamless_loop(left, 0.14)
        right = make_seamless_loop(right, 0.14)
    else:
        left = apply_fade(left, 0.002, 0.025)
        right = apply_fade(right, 0.002, 0.025)
    combined_peak = max(
        max((abs(s) for s in left), default=0.0),
        max((abs(s) for s in right), default=0.0),
    )
    left = [math.tanh(s * 1.12) for s in left]
    right = [math.tanh(s * 1.12) for s in right]
    combined_peak = max(
        max((abs(s) for s in left), default=1e-6),
        max((abs(s) for s in right), default=1e-6),
    )
    gain = min(peak / max(1e-6, combined_peak), 2.8)
    interleaved = array("h")
    for l, r in zip(left, right):
        interleaved.append(int(clamp(l * gain, -0.99, 0.99) * 32767.0))
        interleaved.append(int(clamp(r * gain, -0.99, 0.99) * 32767.0))
    with wave.open(filepath, "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(interleaved.tobytes())


def widen_stereo(mono, delay_samples: int = 19, tilt: float = 0.12):
    n = len(mono)
    left = [0.0] * n
    right = [0.0] * n
    for i in range(n):
        d = mono[i - delay_samples] if i >= delay_samples else 0.0
        left[i] = mono[i] * (1.0 + tilt) - d * 0.14
        right[i] = mono[i] * (1.0 - tilt) + d * 0.24
    return left, right


def white_noise(n: int, seed: int = 42):
    rng = random.Random(seed)
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def pitch_sweep_sine(duration: float, f_start: float, f_end: float, curve: float = 1.0):
    n = int(duration * SAMPLE_RATE)
    out = [0.0] * n
    phase = 0.0
    for i in range(n):
        u = (i / max(1, n - 1)) ** curve
        freq = f_start + (f_end - f_start) * u
        phase += TWO_PI * freq / SAMPLE_RATE
        out[i] = math.sin(phase)
    return out


def fm_metallic(duration: float, carrier_hz: float, mod_ratio: float, mod_index: float, decay_rate: float):
    n = int(duration * SAMPLE_RATE)
    out = [0.0] * n
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-t * decay_rate)
        mod = math.sin(TWO_PI * carrier_hz * mod_ratio * t) * mod_index * env
        out[i] = math.sin(TWO_PI * carrier_hz * t + mod) * env
    return out


def generate_all(out_dir: str):
    os.makedirs(out_dir, exist_ok=True)
    p = lambda name: os.path.join(out_dir, name)

    # 1. Footstep (mono)
    dur = 0.16
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 101), 220.0, 2600.0)
    thump = pitch_sweep_sine(dur, 155.0, 52.0, 0.45)
    metal = fm_metallic(dur, 520.0, 2.41, 2.2, 34.0)
    s = [
        thump[i] * math.exp(-(i / SAMPLE_RATE) * 28.0) * 0.85
        + nz[i] * math.exp(-(i / SAMPLE_RATE) * 32.0) * 0.65
        + metal[i] * 0.25
        for i in range(n)
    ]
    write_wav_mono(p("SFX_Footstep.wav"), s, 0.78)

    # 2. Jump Whoosh (stereo)
    dur = 0.26
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 102), 340.0, 3200.0)
    sw = pitch_sweep_sine(dur, 130.0, 420.0, 0.7)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.sin(min(1.0, t / dur) * math.pi) * math.exp(-t * 4.5)
        s.append(nz[i] * env * 0.85 + sw[i] * env * 0.35)
    l, r = widen_stereo(s, 24)
    write_wav_stereo(p("SFX_JumpWhoosh.wav"), l, r, 0.76)

    # 3. Double Jump Air Thump (stereo)
    dur = 0.32
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 103), 500.0, 4800.0)
    kick = pitch_sweep_sine(dur, 210.0, 62.0, 0.4)
    chime = fm_metallic(dur, 780.0, 1.5, 1.8, 12.0)
    s = [
        kick[i] * math.exp(-(i / SAMPLE_RATE) * 14.0) * 0.85
        + nz[i] * math.exp(-(i / SAMPLE_RATE) * 11.0) * 0.65
        + chime[i] * 0.32
        for i in range(n)
    ]
    l, r = widen_stereo(s, 28)
    write_wav_stereo(p("SFX_DoubleJumpAirThump.wav"), l, r, 0.84)

    # 4. Landing Thud (mono)
    dur = 0.28
    n = int(dur * SAMPLE_RATE)
    sub = pitch_sweep_sine(dur, 140.0, 38.0, 0.38)
    nz = bandpass(white_noise(n, 104), 120.0, 1800.0)
    clack = fm_metallic(dur, 390.0, 2.73, 2.6, 24.0)
    s = [
        sub[i] * math.exp(-(i / SAMPLE_RATE) * 15.0) * 0.95
        + nz[i] * math.exp(-(i / SAMPLE_RATE) * 19.0) * 0.65
        + clack[i] * 0.30
        for i in range(n)
    ]
    write_wav_mono(p("SFX_LandingThud.wav"), s, 0.88)

    # 5. Slide Scrape Loop (stereo seamless)
    dur = 1.35
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 105), 650.0, 4600.0)
    grit = bandpass(white_noise(n, 205), 180.0, 820.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        mod = 0.78 + 0.22 * math.sin(TWO_PI * 3.0 * t)
        ring = math.sin(TWO_PI * 1240.0 * t + math.sin(TWO_PI * 37.0 * t) * 2.5) * 0.14
        s.append((nz[i] * 0.75 + grit[i] * 0.45 + ring) * mod)
    l, r = widen_stereo(s, 17)
    write_wav_stereo(p("SFX_SlideScrapeLoop.wav"), l, r, 0.72, is_loop=True)

    # 6. Wall Run Loop (stereo seamless rapid steps + wind shear)
    dur = 1.20
    n = int(dur * SAMPLE_RATE)
    wind = bandpass(white_noise(n, 106), 300.0, 2400.0)
    step_period = dur / 6.0  # exactly 6 rapid steps per loop
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        local_t = t % step_period
        step_env = math.exp(-local_t * 36.0)
        step_tone = math.sin(TWO_PI * (165.0 - 80.0 * min(1.0, local_t * 14.0)) * local_t) * step_env
        s.append(wind[i] * (0.36 + 0.35 * step_env) + step_tone * 0.75)
    l, r = widen_stereo(s, 21)
    write_wav_stereo(p("SFX_WallRunLoop.wav"), l, r, 0.76, is_loop=True)

    # 7. Wall Climb Grip & 8. Ledge Mantle
    dur = 0.15
    n = int(dur * SAMPLE_RATE)
    cl = fm_metallic(dur, 640.0, 2.13, 3.1, 35.0)
    nz = bandpass(white_noise(n, 107), 400.0, 3400.0)
    s = [cl[i] * 0.65 + nz[i] * math.exp(-(i / SAMPLE_RATE) * 30.0) * 0.55 for i in range(n)]
    l, r = widen_stereo(s, 14)
    write_wav_stereo(p("SFX_WallClimbGrip.wav"), l, r, 0.74)

    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 108), 260.0, 2600.0)
    th = pitch_sweep_sine(dur, 180.0, 75.0, 0.5)
    s = [th[i] * math.exp(-(i / SAMPLE_RATE) * 18.0) * 0.7 + nz[i] * math.sin(math.pi * i / n) * 0.65 for i in range(n)]
    l, r = widen_stereo(s, 20)
    write_wav_stereo(p("SFX_LedgeMantle.wav"), l, r, 0.78)

    # 9. Grapple Cast (launcher click + zipping whip)
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    click = fm_metallic(dur, 1120.0, 2.6, 4.0, 48.0)
    zip_sw = pitch_sweep_sine(dur, 520.0, 2450.0, 0.65)
    nz = bandpass(white_noise(n, 109), 1200.0, 6500.0)
    s = [
        click[i] * 0.75
        + zip_sw[i] * math.exp(-(i / SAMPLE_RATE) * 9.5) * 0.42
        + nz[i] * math.exp(-(i / SAMPLE_RATE) * 11.0) * 0.55
        for i in range(n)
    ]
    l, r = widen_stereo(s, 18)
    write_wav_stereo(p("SFX_GrappleCast.wav"), l, r, 0.84)

    # 10. Grapple Latch (heavy clamp + sub thump)
    dur = 0.28
    n = int(dur * SAMPLE_RATE)
    clamp_m = fm_metallic(dur, 740.0, 1.73, 4.8, 22.0)
    clamp_hi = fm_metallic(dur, 1680.0, 2.31, 3.5, 34.0)
    sub = pitch_sweep_sine(dur, 195.0, 46.0, 0.35)
    s = [
        sub[i] * math.exp(-(i / SAMPLE_RATE) * 14.0) * 0.90
        + clamp_m[i] * 0.72
        + clamp_hi[i] * 0.45
        for i in range(n)
    ]
    l, r = widen_stereo(s, 15)
    write_wav_stereo(p("SFX_GrappleLatch.wav"), l, r, 0.88)

    # 11. Grapple Winch Loop (motorized tension hum)
    dur = 1.15
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 111), 800.0, 3200.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        whir = math.sin(TWO_PI * 260.0 * t + math.sin(TWO_PI * 14.0 * t) * 1.4) * 0.52
        harmonic = math.sin(TWO_PI * 520.0 * t) * 0.28 + math.sin(TWO_PI * 1040.0 * t) * 0.14
        s.append(whir + harmonic + nz[i] * 0.22)
    l, r = widen_stereo(s, 16)
    write_wav_stereo(p("SFX_GrappleWinchLoop.wav"), l, r, 0.68, is_loop=True)

    # 12. Grapple Release
    dur = 0.14
    n = int(dur * SAMPLE_RATE)
    rel = fm_metallic(dur, 980.0, 2.1, 3.0, 38.0)
    sw = pitch_sweep_sine(dur, 1400.0, 380.0, 0.6)
    s = [rel[i] * 0.7 + sw[i] * math.exp(-(i / SAMPLE_RATE) * 25.0) * 0.4 for i in range(n)]
    l, r = widen_stereo(s, 12)
    write_wav_stereo(p("SFX_GrappleRelease.wav"), l, r, 0.75)

    # 13. Assault Rifle Shot (punchy crack + bolt + tight tail)
    dur = 0.24
    n = int(dur * SAMPLE_RATE)
    nz = white_noise(n, 113)
    crack = highpass_1pole(nz, 1400.0)
    body_nz = bandpass(nz, 180.0, 1600.0)
    punch = pitch_sweep_sine(dur, 240.0, 58.0, 0.32)
    bolt = fm_metallic(dur, 1280.0, 2.47, 3.8, 36.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        bolt_delayed = bolt[i - int(0.035 * SAMPLE_RATE)] * 0.36 if t >= 0.035 else 0.0
        val = (
            crack[i] * math.exp(-t * 48.0) * 1.05
            + body_nz[i] * math.exp(-t * 19.0) * 0.85
            + punch[i] * math.exp(-t * 24.0) * 0.95
            + bolt_delayed
        )
        s.append(val)
    write_wav_mono(p("SFX_RifleFire.wav"), s, 0.90)

    # 14. Boost Shotgun Cannon Boom (deep sub kick + crunchy plasma buckshot)
    dur = 0.52
    n = int(dur * SAMPLE_RATE)
    nz = white_noise(n, 114)
    blast_hi = bandpass(nz, 600.0, 5500.0)
    blast_lo = lowpass_1pole(nz, 520.0)
    sub = pitch_sweep_sine(dur, 185.0, 34.0, 0.30)
    ring = fm_metallic(dur, 420.0, 1.87, 4.5, 11.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        val = (
            sub[i] * math.exp(-t * 7.8) * 1.25
            + blast_lo[i] * math.exp(-t * 9.5) * 1.05
            + blast_hi[i] * math.exp(-t * 16.0) * 0.92
            + ring[i] * 0.34
        )
        s.append(val)
    write_wav_mono(p("SFX_ShotgunBoom.wav"), s, 0.93)

    # 15. Shotgun Boost Whoosh (stereo concussive air rush)
    dur = 0.38
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 115), 220.0, 3400.0)
    sw = pitch_sweep_sine(dur, 320.0, 75.0, 0.45)
    s = [
        nz[i] * math.sin(min(1.0, (i / n) ** 0.45) * math.pi) * 0.9
        + sw[i] * math.exp(-(i / SAMPLE_RATE) * 9.0) * 0.65
        for i in range(n)
    ]
    l, r = widen_stereo(s, 30)
    write_wav_stereo(p("SFX_ShotgunBoostWhoosh.wav"), l, r, 0.85)

    # 16-21. Weapon Reload / Empty / Pickup / Throw / Clatter
    dur = 0.28
    n = int(dur * SAMPLE_RATE)
    c1 = fm_metallic(dur, 860.0, 2.2, 3.2, 32.0)
    sl = bandpass(white_noise(n, 116), 700.0, 3800.0)
    s = [c1[i] * 0.75 + sl[i] * math.exp(-abs((i / SAMPLE_RATE) - 0.11) * 28.0) * 0.55 for i in range(n)]
    write_wav_mono(p("SFX_WeaponReloadMagOut.wav"), s, 0.80)

    dur = 0.45
    n = int(dur * SAMPLE_RATE)
    s = [0.0] * n
    mag_in = fm_metallic(0.18, 620.0, 1.95, 3.6, 26.0)
    rack = fm_metallic(0.20, 1180.0, 2.53, 4.2, 24.0)
    for i in range(len(mag_in)):
        s[i] += mag_in[i] * 0.85
    off = int(0.21 * SAMPLE_RATE)
    for i in range(min(len(rack), n - off)):
        s[off + i] += rack[i] * 0.90
    write_wav_mono(p("SFX_WeaponReloadComplete.wav"), s, 0.85)

    dur = 0.09
    s = fm_metallic(dur, 1740.0, 2.77, 4.2, 58.0)
    write_wav_mono(p("SFX_WeaponEmptyClick.wav"), s, 0.75)

    dur = 0.22
    c_lo = fm_metallic(dur, 580.0, 2.1, 3.0, 28.0)
    c_hi = fm_metallic(dur, 1420.0, 2.4, 3.4, 34.0)
    s = [c_lo[i] * 0.65 + (c_hi[i - 1800] * 0.72 if i >= 1800 else 0.0) for i in range(len(c_lo))]
    l, r = widen_stereo(s, 15)
    write_wav_stereo(p("SFX_WeaponPickup.wav"), l, r, 0.80)

    dur = 0.26
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 120), 280.0, 2400.0)
    s = [nz[i] * math.sin(math.pi * (i / n) ** 0.6) * 0.85 for i in range(n)]
    l, r = widen_stereo(s, 25)
    write_wav_stereo(p("SFX_WeaponThrow.wav"), l, r, 0.78)

    dur = 0.30
    b1 = fm_metallic(0.16, 720.0, 2.63, 4.4, 26.0)
    b2 = fm_metallic(0.14, 910.0, 2.39, 3.6, 32.0)
    n = int(dur * SAMPLE_RATE)
    s = [0.0] * n
    for i in range(len(b1)):
        s[i] += b1[i] * 0.88
    off = int(0.11 * SAMPLE_RATE)
    for i in range(min(len(b2), n - off)):
        s[off + i] += b2[i] * 0.52
    write_wav_mono(p("SFX_WeaponThrowClatter.wav"), s, 0.82)

    # 22-24. Katana Slash, Hit, and Bounce Chime
    dur = 0.30
    n = int(dur * SAMPLE_RATE)
    shing1 = fm_metallic(dur, 2480.0, 1.414, 2.4, 13.0)
    shing2 = fm_metallic(dur, 3720.0, 1.732, 1.8, 16.0)
    whoosh = bandpass(white_noise(n, 122), 700.0, 5200.0)
    sw = pitch_sweep_sine(dur, 620.0, 180.0, 0.55)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        w_env = math.sin(min(1.0, t / 0.22) * math.pi) if t < 0.22 else 0.0
        s.append(shing1[i] * 0.42 + shing2[i] * 0.28 + whoosh[i] * w_env * 0.88 + sw[i] * w_env * 0.38)
    l, r = widen_stereo(s, 22)
    write_wav_stereo(p("SFX_KatanaSlash.wav"), l, r, 0.88)

    dur = 0.22
    n = int(dur * SAMPLE_RATE)
    bite = fm_metallic(dur, 1360.0, 2.19, 5.2, 24.0)
    spark = highpass_1pole(white_noise(n, 123), 2400.0)
    sub = pitch_sweep_sine(dur, 260.0, 72.0, 0.35)
    s = [
        bite[i] * 0.82
        + spark[i] * math.exp(-(i / SAMPLE_RATE) * 32.0) * 0.65
        + sub[i] * math.exp(-(i / SAMPLE_RATE) * 20.0) * 0.72
        for i in range(n)
    ]
    write_wav_mono(p("SFX_KatanaHit.wav"), s, 0.89)

    dur = 0.58
    n = int(dur * SAMPLE_RATE)
    sub_drop = pitch_sweep_sine(dur, 220.0, 42.0, 0.38)
    h1 = fm_metallic(dur, 880.0, 1.5, 1.6, 5.5)
    h2 = fm_metallic(dur, 1320.0, 2.0, 1.3, 6.2)
    h3 = fm_metallic(dur, 1760.0, 1.25, 1.1, 7.5)
    s = [
        sub_drop[i] * math.exp(-(i / SAMPLE_RATE) * 6.5) * 0.92
        + h1[i] * 0.48
        + h2[i] * 0.38
        + h3[i] * 0.28
        for i in range(n)
    ]
    l, r = widen_stereo(s, 32)
    write_wav_stereo(p("SFX_KatanaBounce.wav"), l, r, 0.90)

    # 25-28. Drone Hover, Crit Chime, Armor Deflect, Drone Explosion
    dur = 1.25
    n = int(dur * SAMPLE_RATE)
    air = bandpass(white_noise(n, 125), 250.0, 1100.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        r1 = math.sin(TWO_PI * 128.0 * t + math.sin(TWO_PI * 4.8 * t) * 0.8) * 0.55
        r2 = math.sin(TWO_PI * 192.0 * t) * 0.32
        s.append(r1 + r2 + air[i] * 0.20)
    write_wav_mono(p("SFX_DroneHoverLoop.wav"), s, 0.64, is_loop=True)

    dur = 0.26
    b_lo = fm_metallic(dur, 1568.0, 1.5, 1.4, 14.0)
    b_hi = fm_metallic(dur, 2352.0, 2.0, 1.2, 17.0)
    s = [b_lo[i] * 0.68 + b_hi[i] * 0.52 for i in range(len(b_lo))]
    l, r = widen_stereo(s, 16)
    write_wav_stereo(p("SFX_CritChime.wav"), l, r, 0.84)

    dur = 0.20
    ric = pitch_sweep_sine(dur, 2850.0, 1420.0, 0.5)
    ping = fm_metallic(dur, 2120.0, 2.71, 3.8, 26.0)
    s = [ping[i] * 0.72 + ric[i] * math.exp(-(i / SAMPLE_RATE) * 22.0) * 0.45 for i in range(len(ping))]
    l, r = widen_stereo(s, 14)
    write_wav_stereo(p("SFX_ArmorDeflect.wav"), l, r, 0.78)

    dur = 0.62
    n = int(dur * SAMPLE_RATE)
    nz = white_noise(n, 128)
    boom = lowpass_1pole(nz, 650.0)
    shrap = fm_metallic(dur, 940.0, 2.83, 5.5, 9.5)
    sub = pitch_sweep_sine(dur, 175.0, 36.0, 0.35)
    s = [
        sub[i] * math.exp(-(i / SAMPLE_RATE) * 6.5) * 1.05
        + boom[i] * math.exp(-(i / SAMPLE_RATE) * 7.8) * 0.92
        + shrap[i] * 0.42
        for i in range(n)
    ]
    write_wav_mono(p("SFX_DroneExplosion.wav"), s, 0.90)

    # 29-38. Boss Audio Suite
    # Boss Intro Rise (2.6s deep hydraulic rumble + rising brassy horn)
    dur = 2.60
    n = int(dur * SAMPLE_RATE)
    rumble = lowpass_1pole(white_noise(n, 129), 260.0)
    s = []
    phase = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        u = i / max(1, n - 1)
        freq = 52.0 + 68.0 * (u ** 1.4)
        phase += TWO_PI * freq / SAMPLE_RATE
        # Saw-like brass harmonics
        brass = math.sin(phase) * 0.65 + math.sin(phase * 2.0) * 0.35 + math.sin(phase * 3.0) * 0.22
        env = min(1.0, u * 3.2) * (0.75 + 0.25 * u)
        s.append((brass * 0.72 + rumble[i] * 0.65) * env)
    write_wav_mono(p("SFX_BossIntroRise.wav"), s, 0.86)

    # Boss Intro Arrival (1.1s colossal horn + sub drop + armor slam)
    dur = 1.15
    n = int(dur * SAMPLE_RATE)
    sub = pitch_sweep_sine(dur, 150.0, 30.0, 0.32)
    slam = fm_metallic(dur, 320.0, 2.17, 5.2, 6.5)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        horn = (math.sin(TWO_PI * 65.4 * t) + 0.55 * math.sin(TWO_PI * 130.8 * t) + 0.3 * math.sin(TWO_PI * 196.2 * t)) * math.exp(-t * 2.4)
        s.append(sub[i] * math.exp(-t * 3.8) * 1.1 + horn * 0.65 + slam[i] * 0.48)
    write_wav_mono(p("SFX_BossIntroArrival.wav"), s, 0.93)

    # Shockwave Charge (0.8s turbine whine)
    dur = 0.82
    n = int(dur * SAMPLE_RATE)
    w1 = pitch_sweep_sine(dur, 180.0, 920.0, 1.5)
    w2 = pitch_sweep_sine(dur, 360.0, 1840.0, 1.5)
    s = [(w1[i] * 0.65 + w2[i] * 0.35) * (0.25 + 0.75 * (i / n)) for i in range(n)]
    write_wav_mono(p("SFX_BossShockwaveCharge.wav"), s, 0.82)

    # Shockwave Slam (0.85s ground-shaking anvil boom)
    dur = 0.85
    n = int(dur * SAMPLE_RATE)
    sub = pitch_sweep_sine(dur, 190.0, 28.0, 0.28)
    anvil = fm_metallic(dur, 460.0, 2.37, 5.5, 8.5)
    roar = bandpass(white_noise(n, 132), 80.0, 1400.0)
    s = [
        sub[i] * math.exp(-(i / SAMPLE_RATE) * 4.5) * 1.2
        + roar[i] * math.exp(-(i / SAMPLE_RATE) * 6.2) * 0.9
        + anvil[i] * 0.55
        for i in range(n)
    ]
    write_wav_mono(p("SFX_BossShockwaveSlam.wav"), s, 0.93)

    # Beam Siren (0.9s targeting lock-on + charge)
    dur = 0.90
    n = int(dur * SAMPLE_RATE)
    chg = pitch_sweep_sine(dur, 340.0, 1480.0, 1.3)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        beep_gate = 1.0 if (int(t * 10.0) % 2 == 0) else 0.2
        siren = math.sin(TWO_PI * 1180.0 * t) * beep_gate * 0.45
        s.append(siren + chg[i] * 0.55)
    write_wav_mono(p("SFX_BossBeamSiren.wav"), s, 0.82)

    # Beam Fire & Beam Hum Loop
    dur = 0.36
    n = int(dur * SAMPLE_RATE)
    nz = bandpass(white_noise(n, 134), 400.0, 5000.0)
    zap = pitch_sweep_sine(dur, 1600.0, 220.0, 0.4)
    s = [zap[i] * math.exp(-(i / SAMPLE_RATE) * 11.0) * 0.85 + nz[i] * math.exp(-(i / SAMPLE_RATE) * 10.0) * 0.80 for i in range(n)]
    write_wav_mono(p("SFX_BossBeamFire.wav"), s, 0.88)

    dur = 1.20
    n = int(dur * SAMPLE_RATE)
    sizzle = bandpass(white_noise(n, 135), 900.0, 4800.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        laser = math.sin(TWO_PI * 110.0 * t + math.sin(TWO_PI * 55.0 * t) * 2.8) * 0.65
        hi = math.sin(TWO_PI * 440.0 * t + math.sin(TWO_PI * 15.0 * t) * 1.5) * 0.25
        s.append(laser + hi + sizzle[i] * 0.35)
    write_wav_mono(p("SFX_BossBeamLoop.wav"), s, 0.78, is_loop=True)

    # Petal Hydraulic Hiss + Hinge Clunk
    dur = 0.68
    n = int(dur * SAMPLE_RATE)
    hiss = bandpass(white_noise(n, 136), 1400.0, 6200.0)
    clunk = fm_metallic(0.28, 380.0, 2.11, 4.2, 16.0)
    s = [hiss[i] * math.sin(math.pi * (i / n) ** 0.7) * 0.72 for i in range(n)]
    off = int(0.36 * SAMPLE_RATE)
    for i in range(min(len(clunk), n - off)):
        s[off + i] += clunk[i] * 0.90
    write_wav_mono(p("SFX_BossPetalHydraulic.wav"), s, 0.85)

    # Phase 2 Blast Horn
    dur = 1.10
    n = int(dur * SAMPLE_RATE)
    sub = pitch_sweep_sine(dur, 240.0, 35.0, 0.35)
    nz = bandpass(white_noise(n, 137), 200.0, 3600.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        chord = (math.sin(TWO_PI * 98.0 * t) + math.sin(TWO_PI * 146.8 * t) * 0.7 + math.sin(TWO_PI * 196.0 * t) * 0.5) * math.exp(-t * 2.5)
        s.append(sub[i] * math.exp(-t * 4.0) * 1.0 + chord * 0.55 + nz[i] * math.exp(-t * 5.5) * 0.65)
    write_wav_mono(p("SFX_BossPhase2Blast.wav"), s, 0.92)

    # Boss Defeat Multi-Boom Shutdown
    dur = 1.50
    n = int(dur * SAMPLE_RATE)
    nz = lowpass_1pole(white_noise(n, 138), 900.0)
    pwr_down = pitch_sweep_sine(dur, 620.0, 38.0, 0.65)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        e1 = math.exp(-t * 5.0)
        e2 = math.exp(-max(0.0, t - 0.38) * 5.5) if t >= 0.38 else 0.0
        e3 = math.exp(-max(0.0, t - 0.78) * 3.8) if t >= 0.78 else 0.0
        env = e1 * 0.8 + e2 * 0.85 + e3 * 1.1
        s.append(nz[i] * env * 0.9 + pwr_down[i] * math.exp(-t * 1.6) * 0.55)
    write_wav_mono(p("SFX_BossDefeatBoom.wav"), s, 0.93)

    # 39-44. UI & Ambient Suite
    # Facility Ambient Loop (2.5s dark sci-fi reactor room-tone bed)
    dur = 2.50
    n = int(dur * SAMPLE_RATE)
    air = lowpass_1pole(white_noise(n, 139), 340.0)
    s = []
    for i in range(n):
        t = i / SAMPLE_RATE
        drone = math.sin(TWO_PI * 55.0 * t) * 0.42 + math.sin(TWO_PI * 82.5 * t) * 0.24 + math.sin(TWO_PI * 110.0 * t + math.sin(TWO_PI * 0.8 * t)) * 0.18
        s.append(drone + air[i] * 0.32)
    l, r = widen_stereo(s, 40)
    write_wav_stereo(p("SFX_FacilityAmbientLoop.wav"), l, r, 0.52, is_loop=True)

    # Checkpoint Chime (2-note uplifting confirmation)
    dur = 0.52
    n = int(dur * SAMPLE_RATE)
    n1 = fm_metallic(dur, 587.33, 2.0, 0.9, 7.5)  # D5
    n2 = fm_metallic(dur, 880.00, 2.0, 0.8, 6.5)  # A5
    s = [0.0] * n
    for i in range(n):
        s[i] += n1[i] * 0.65
    off = int(0.11 * SAMPLE_RATE)
    for i in range(n - off):
        s[off + i] += n2[i] * 0.80
    l, r = widen_stereo(s, 22)
    write_wav_stereo(p("SFX_CheckpointChime.wav"), l, r, 0.80)

    # Tutorial Ping
    dur = 0.24
    s = fm_metallic(dur, 1174.66, 2.0, 0.7, 15.0)
    l, r = widen_stereo(s, 14)
    write_wav_stereo(p("SFX_TutorialPing.wav"), l, r, 0.72)

    # Player Hit Thump
    dur = 0.26
    n = int(dur * SAMPLE_RATE)
    th = pitch_sweep_sine(dur, 175.0, 44.0, 0.35)
    st = bandpass(white_noise(n, 142), 900.0, 4200.0)
    s = [th[i] * math.exp(-(i / SAMPLE_RATE) * 14.0) * 0.95 + st[i] * math.exp(-(i / SAMPLE_RATE) * 22.0) * 0.45 for i in range(n)]
    l, r = widen_stereo(s, 16)
    write_wav_stereo(p("SFX_PlayerHit.wav"), l, r, 0.88)

    # Low-HP Heartbeat Loop (0.95s lub-dub)
    dur = 0.95
    n = int(dur * SAMPLE_RATE)
    s = [0.0] * n
    lub = pitch_sweep_sine(0.22, 92.0, 36.0, 0.4)
    dub = pitch_sweep_sine(0.20, 108.0, 40.0, 0.4)
    for i in range(len(lub)):
        s[i + int(0.04 * SAMPLE_RATE)] += lub[i] * math.exp(-(i / SAMPLE_RATE) * 15.0) * 0.95
    off = int(0.27 * SAMPLE_RATE)
    for i in range(len(dub)):
        s[off + i] += dub[i] * math.exp(-(i / SAMPLE_RATE) * 17.0) * 0.78
    l, r = widen_stereo(s, 8)
    write_wav_stereo(p("SFX_LowHPHeartbeatLoop.wav"), l, r, 0.82, is_loop=True)

    # Victory Fanfare (1.8s lush sci-fi chord D4-A4-D5-F#5-A5)
    dur = 1.85
    n = int(dur * SAMPLE_RATE)
    freqs = [146.83, 293.66, 440.00, 587.33, 739.99, 880.00]
    s = [0.0] * n
    for idx, f in enumerate(freqs):
        delay = int(idx * 0.045 * SAMPLE_RATE)
        for i in range(delay, n):
            t = (i - delay) / SAMPLE_RATE
            atk = min(1.0, t / 0.06)
            dec = math.exp(-t * 1.45)
            tone = math.sin(TWO_PI * f * t + math.sin(TWO_PI * f * 2.0 * t) * 0.45 * dec)
            s[i] += tone * atk * dec * (0.35 if idx > 1 else 0.48)
    l, r = widen_stereo(s, 36)
    write_wav_stereo(p("SFX_VictoryFanfare.wav"), l, r, 0.86)

    wavs = sorted(f for f in os.listdir(out_dir) if f.endswith(".wav"))
    print(f"Synthesized {len(wavs)} mastered 44.1kHz 16-bit WAV files in {out_dir}")


if __name__ == "__main__":
    project_root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    target_dir = os.path.join(project_root, "Saved", "GeneratedAssets", "Audio")
    generate_all(target_dir)
