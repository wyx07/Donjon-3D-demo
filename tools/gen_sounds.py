#!/usr/bin/env python
"""Procedurally synthesizes all placeholder SFX for Donjon 3D.

Every sound in the game is generated here (pure stdlib, no deps) and written
to demo/assets/audio/ as 16-bit mono WAV. Re-run after tweaking:

    python tools/gen_sounds.py

Design notes:
  - Each enemy type gets a deliberately distinct footstep timbre so the player
    can identify *what* is walking by ear (core mechanic):
      grunt   -> low heavy thud
      stalker -> sharp light ticks
      brute   -> deep booming stomps with a fake room echo
  - The player character is silent by design (no footstep asset exists).
"""

import math
import os
import random
import struct
import wave

SR = 44100
OUT_DIR = os.path.join(os.path.dirname(__file__), "..", "demo", "assets", "audio")
rng = random.Random(7)


# ---------------------------------------------------------------------------
# sample helpers
# ---------------------------------------------------------------------------

def silence(dur: float) -> list[float]:
    return [0.0] * int(SR * dur)


def add(dst: list[float], src: list[float], at: float = 0.0, gain: float = 1.0) -> None:
    off = int(SR * at)
    for i, s in enumerate(src):
        j = off + i
        if 0 <= j < len(dst):
            dst[j] += s * gain


def sine(freq: float, dur: float, decay: float = 0.0, sweep_to: float | None = None) -> list[float]:
    """Sine (optionally exponentially decaying, optionally frequency-sweeping)."""
    n = int(SR * dur)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SR
        f = freq
        if sweep_to is not None:
            # exponential glide from freq to sweep_to across the duration
            k = t / dur
            f = freq * (sweep_to / freq) ** k
        phase += 2.0 * math.pi * f / SR
        s = math.sin(phase)
        if decay > 0.0:
            s *= math.exp(-t / decay)
        out.append(s)
    return out


def noise(dur: float) -> list[float]:
    return [rng.uniform(-1.0, 1.0) for _ in range(int(SR * dur))]


def lowpass(samples: list[float], cutoff: float) -> list[float]:
    """Simple one-pole lowpass."""
    rc = 1.0 / (2.0 * math.pi * cutoff)
    dt = 1.0 / SR
    alpha = dt / (rc + dt)
    out = []
    prev = 0.0
    for s in samples:
        prev += alpha * (s - prev)
        out.append(prev)
    return out


def highpass(samples: list[float], cutoff: float) -> list[float]:
    """Simple one-pole highpass."""
    lp = lowpass(samples, cutoff)
    return [s - l for s, l in zip(samples, lp)]


def adsr(samples: list[float], attack: float, release: float) -> list[float]:
    """Attack/release envelope; sustain is full scale."""
    n = len(samples)
    na, nr = int(SR * attack), int(SR * release)
    out = []
    for i in range(n):
        g = 1.0
        if na > 0 and i < na:
            g = i / na
        if nr > 0 and i > n - nr:
            g = min(g, (n - i) / nr)
        out.append(samples[i] * g)
    return out


def drive(samples: list[float], amount: float = 3.0) -> list[float]:
    """Soft clip via tanh for grit."""
    return [math.tanh(s * amount) for s in samples]


def normalize(samples: list[float], peak: float = 0.9) -> list[float]:
    m = max(1e-9, max(abs(s) for s in samples))
    return [s / m * peak for s in samples]


def write_wav(name: str, samples: list[float]) -> None:
    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, name)
    pcm = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in samples)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm)
    print(f"  {name:<22} {len(samples) / SR:5.2f}s  {len(pcm) / 1024:6.1f} KiB")


def write_wav_stereo(name: str, left: list[float], right: list[float]) -> None:
    """True stereo output (2 channels). The ambience bed is the one sound that
    is deliberately stereo -- everything else stays mono so the engine can
    pan it in 3D (mono sources are required for positional audio)."""
    os.makedirs(OUT_DIR, exist_ok=True)
    n = min(len(left), len(right))
    pcm = b"".join(
        struct.pack("<hh", int(max(-1.0, min(1.0, left[i])) * 32767),
                    int(max(-1.0, min(1.0, right[i])) * 32767))
        for i in range(n))
    path = os.path.join(OUT_DIR, name)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm)
    print(f"  {name:<22} {n / SR:5.2f}s  {len(pcm) / 1024:6.1f} KiB  (stereo)")


# ---------------------------------------------------------------------------
# sounds
# ---------------------------------------------------------------------------

def footstep_grunt() -> list[float]:
    """Red grunt: medium-heavy dull thud. Body: 75 Hz thump + filtered noise."""
    out = silence(0.17)
    add(out, sine(78, 0.15, decay=0.045))
    thump = drive(lowpass(noise(0.08), 320), 1.6)
    add(out, adsr(thump, 0.004, 0.07), gain=0.8)
    # faint heel click for texture
    click = highpass(noise(0.02), 1800)
    add(out, adsr(click, 0.001, 0.015), gain=0.25)
    return normalize(out, 0.88)


def footstep_stalker() -> list[float]:
    """Purple stalker: quick, sharp, high-pitched ticks. Much lighter than grunt."""
    out = silence(0.09)
    tick = highpass(lowpass(noise(0.05), 5200), 1300)
    add(out, adsr(tick, 0.001, 0.035), gain=0.9)
    add(out, adsr(sine(1150, 0.06, decay=0.02), 0.001, 0.04), gain=0.22)
    return normalize(out, 0.62)


def footstep_brute() -> list[float]:
    """Green brute: huge slow boom with a slap-back echo (heavy creature)."""
    out = silence(0.42)
    add(out, sine(46, 0.34, decay=0.10))
    body = drive(lowpass(noise(0.12), 160), 2.0)
    add(out, adsr(body, 0.006, 0.11), gain=0.95)
    # fake room echo: two delayed, darker copies
    echo = lowpass(normalize(body, 1.0), 220)
    add(out, echo, at=0.11, gain=0.38)
    add(out, lowpass(echo, 180), at=0.23, gain=0.18)
    return normalize(out, 0.95)


def pebble_clack() -> list[float]:
    """Thrown stone hitting stone: bright double click."""
    out = silence(0.13)
    click = highpass(noise(0.012), 900)
    add(out, adsr(click, 0.0008, 0.01), gain=1.0)
    add(out, adsr(sine(2150, 0.07, decay=0.022), 0.0008, 0.05), gain=0.5)
    add(out, adsr(sine(3320, 0.05, decay=0.014), 0.0008, 0.04), gain=0.3)
    add(out, adsr(highpass(noise(0.01), 700), 0.0008, 0.009), at=0.035, gain=0.55)
    return normalize(out, 0.8)


def whistle() -> list[float]:
    """Player whistle: breathy warbling tone, carries far."""
    dur = 0.6
    n = int(SR * dur)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SR
        vib = 65.0 * math.sin(2.0 * math.pi * 6.2 * t)
        f = 1980.0 + vib
        phase += 2.0 * math.pi * f / SR
        s = math.sin(phase) + 0.28 * math.sin(2.0 * phase)
        breath = rng.uniform(-1, 1) * 0.22
        out.append(s + breath)
    out = lowpass(out, 4200)
    return normalize(adsr(out, 0.07, 0.16), 0.66)


def spike_snap() -> list[float]:
    """Trap springing: harsh metallic snap with inharmonic ringing partials."""
    out = silence(0.3)
    strike = highpass(noise(0.014), 600)
    add(out, adsr(strike, 0.0006, 0.012), gain=1.0)
    for f, a, d in [(1740, 0.50, 0.055), (2430, 0.34, 0.045), (3620, 0.26, 0.035), (5150, 0.16, 0.028)]:
        add(out, adsr(sine(f, d * 3, decay=d), 0.0006, d * 2), gain=a)
    # mechanical clunk underneath
    add(out, adsr(drive(lowpass(noise(0.05), 400), 1.8), 0.002, 0.045), gain=0.7)
    return normalize(out, 0.92)


def death_growl() -> list[float]:
    """Enemy dying on the spikes: descending distorted growl + squelch."""
    dur = 0.62
    n = int(SR * dur)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SR
        k = t / dur
        f = 240.0 * (70.0 / 240.0) ** k
        f *= 1.0 + 0.06 * math.sin(2.0 * math.pi * 11.0 * t)  # pain wobble
        phase += 2.0 * math.pi * f / SR
        saw = 2.0 * (phase / (2.0 * math.pi) % 1.0) - 1.0
        out.append(saw)
    out = drive(lowpass(out, 850), 2.4)
    squelch = lowpass(noise(dur), 500)
    out = [s * (1.0 - 0.35 * k) + q * 0.4 * (1.0 - k)
           for s, q, k in zip(out, squelch, [i / n for i in range(n)])]
    return normalize(adsr(out, 0.01, 0.2), 0.86)


def caught_sting() -> list[float]:
    """Player caught: dissonant swelling cluster."""
    out = silence(0.9)
    for f, g in [(196, 0.6), (208, 0.6), (392, 0.4), (415, 0.4)]:
        tone = drive(lowpass(sine(f, 0.9, sweep_to=f * 0.94), 1200), 2.0)
        add(out, adsr(tone, 0.18, 0.45), gain=g)
    rumble = lowpass(noise(0.9), 120)
    add(out, adsr(rumble, 0.2, 0.5), gain=0.7)
    return normalize(out, 0.85)


def win_chime() -> list[float]:
    """All enemies cleared: soft three-note arpeggio."""
    out = silence(1.25)
    for i, f in enumerate([523.25, 659.25, 783.99]):
        tone = adsr(sine(f, 0.9, decay=0.4), 0.01, 0.6)
        add(out, tone, at=i * 0.16, gain=0.8)
        add(out, adsr(sine(f * 2, 0.5, decay=0.15), 0.01, 0.3), at=i * 0.16, gain=0.15)
    return normalize(out, 0.55)


def _rumble_channel(seed: int, dur: float = 8.0, pan_phase: float = 0.0) -> list[float]:
    """One channel of the ambience bed: brown noise + slow amplitude wander."""
    r = random.Random(seed)
    xf = 0.5
    n = int(SR * (dur + xf))
    raw = []
    acc = 0.0
    for i in range(n):
        t = i / SR
        acc = acc * 0.995 + r.uniform(-1, 1) * 0.005  # brown-ish noise
        lfo = 1.0 + 0.22 * math.sin(2.0 * math.pi * (0.09 + 0.013 * seed) * t + pan_phase)
        raw.append(acc * lfo)
    raw = lowpass(raw, 130)
    nf = int(SR * dur)
    out = raw[:nf]
    xn = int(SR * xf)
    for i in range(xn):  # crossfade tail into head so the loop point is inaudible
        k = i / xn
        out[i] = out[i] * k + raw[nf + i] * (1.0 - k)
    return out


def ambience_loop() -> tuple[list[float], list[float]]:
    """Dark dungeon rumble bed. Seamless 8 s loop, true stereo: the two
    channels wander out of phase so the bed feels wide and alive."""
    left = _rumble_channel(11, pan_phase=0.0)
    right = _rumble_channel(23, pan_phase=1.7)
    return normalize(left, 0.5), normalize(right, 0.5)


def main() -> None:
    print("Generating SFX ->", os.path.normpath(OUT_DIR))
    write_wav("footstep_grunt.wav", footstep_grunt())
    write_wav("footstep_stalker.wav", footstep_stalker())
    write_wav("footstep_brute.wav", footstep_brute())
    write_wav("pebble_clack.wav", pebble_clack())
    write_wav("whistle.wav", whistle())
    write_wav("spike_snap.wav", spike_snap())
    write_wav("death_growl.wav", death_growl())
    write_wav("caught_sting.wav", caught_sting())
    write_wav("win_chime.wav", win_chime())
    left, right = ambience_loop()
    write_wav_stereo("ambience_loop.wav", left, right)
    print("Done.")


if __name__ == "__main__":
    main()
