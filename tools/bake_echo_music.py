#!/usr/bin/env python3
"""Bakes Echo Runner's music, the one sound it does not share with another game.

    apt install ffmpeg
    pip install numpy scipy
    python3 tools/bake_echo_music.py

Synthesized here (no samples), with the toolkit of bake_sounds.py. Output:
    app/src/main/assets/music/arcade/echo_neon.wav  IMA ADPCM stereo, 22050 Hz, loops
"""
import subprocess
import tempfile
import zlib
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly

import bake_sounds as kit
from bake_sounds import (ASSETS, OUT_SR, SR, bandpass, env, highpass, lowpass, mix, noise, samples, saw,
                         sine, square, thump, time, write_pcm)


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12)


class Track:
    """A loop: everything added past the end wraps round to the start."""

    def __init__(self, bpm, bars):
        self.beat = 60.0 / bpm
        self.length = samples(self.beat * 4 * bars)
        self.stereo = np.zeros((self.length, 2))

    def add(self, x, beat, gain=1.0, pan=0.0, echo=0.0):
        start = samples(beat * self.beat)
        sides = np.array([min(1.0, 1.0 - pan), min(1.0, 1.0 + pan)]) * gain
        taps = [(0, 1.0, sides)]
        if echo:
            step = samples(self.beat * 0.75)
            taps += [(step, echo, sides[::-1]), (step * 2, echo * 0.5, sides)]
        for delay, level, side in taps:
            at = (start + delay + np.arange(len(x))) % self.length
            np.add.at(self.stereo, at, x[:, None] * (level * side)[None, :])


def pad(keys, seconds, cutoff=1500, attack=0.5):
    out = 0
    for k in keys:
        for detune in (-0.09, 0.0, 0.11):
            out = out + saw(hz(k + detune), seconds)
    out = lowpass(out / (len(keys) * 3), cutoff)
    n = samples(attack)
    out[:n] *= np.linspace(0, 1, n)
    out[-n:] *= np.linspace(1, 0, n)
    return out


def bass(key, seconds, cutoff=650):
    x = saw(hz(key), seconds) * 0.6 + square(hz(key - 12), seconds) * 0.4
    return env(lowpass(x, cutoff), 0.005, seconds * 0.8, 0.02)


def pluck(key, seconds=0.35, decay=0.09, bright=3500):
    x = square(hz(key), seconds) * 0.5 + saw(hz(key + 0.07), seconds) * 0.5
    return env(lowpass(x, bright), 0.003, decay)


def lead(key, seconds):
    t = time(seconds)
    phase = 2 * np.pi * np.cumsum(hz(key) * (1 + 0.006 * np.sin(2 * np.pi * 5.5 * t))) / SR
    x = np.sin(phase) + 0.35 * np.sin(2 * phase) + 0.15 * np.sin(3 * phase)
    return env(x, 0.03, seconds * 0.9, 0.08)


def kick():
    return mix((thump(150, 46, 0.22, 0.07), 1.0), (env(highpass(noise(0.01), 2000), 0.001, 0.003), 0.3))


def snare():
    return mix((env(bandpass(noise(0.2), 1100, 7000), 0.001, 0.05), 0.8), (thump(230, 160, 0.1, 0.035), 0.6))


def hat(decay=0.015):
    return env(highpass(noise(0.08), 7000), 0.001, decay)


def echo_neon():
    """Bright synthwave: Am F C G."""
    t = Track(118, 16)
    chords = [(57, [57, 60, 64]), (53, [57, 60, 65]), (48, [55, 60, 64]), (55, [55, 59, 62])]
    hook = [(0, 76, 1.5), (1.5, 74, .5), (2, 72, 1), (3, 69, 1), (4, 72, 2), (6, 69, 1), (7, 72, 1),
            (8, 79, 1.5), (9.5, 76, .5), (10, 72, 1), (11, 74, 1), (12, 74, 2.5), (14.5, 71, .5), (15, 74, 1)]
    drums = (kick(), snare(), hat(), hat(0.05))
    for bar in range(16):
        root, chord = chords[bar % 4]
        b = bar * 4
        t.add(pad(chord, t.beat * 4.3, 1300, 0.12), b, 0.30)
        for i in range(8):
            t.add(bass(root - 24 + (12 if i % 2 else 0), t.beat * 0.45), b + i * 0.5, 0.42)
        for i in range(4):
            t.add(drums[0], b + i, 0.75)
            t.add(drums[3 if i == 3 else 2], b + i + 0.5, 0.16, 0.25)
            if i % 2:
                t.add(drums[1], b + i, 0.36)
        if bar >= 4:
            arp = [chord[0] + 12, chord[1] + 12, chord[2] + 12, chord[1] + 24]
            for i in range(16):
                t.add(pluck(arp[i % 4], 0.2, 0.05), b + i * 0.25, 0.10 if bar < 8 else 0.14, -0.35 if i % 2 else 0.35)
    for at, key, length in hook:
        t.add(lead(key, length * t.beat), 32 + at, 0.20, 0.0, 0.35)
        t.add(lead(key, length * t.beat), 48 + at, 0.20, 0.0, 0.35)
    return t


def bake(track):
    body = track().stereo
    # Filter a doubled copy and keep the second pass, so the seam stays clean.
    both = np.vstack([body, body])
    body = np.stack([highpass(both[:, 0], 32), highpass(both[:, 1], 32)], axis=1)[len(body):]
    body = resample_poly(np.vstack([body[-200:], body, body[:200]]), 1, SR // OUT_SR, axis=0)[100:-100]
    body *= 10 ** (-19 / 20) / np.sqrt(np.mean(body ** 2))
    body = np.tanh(body / 0.9) * 0.9
    path = ASSETS / f"music/arcade/{track.__name__}.wav"
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "a.wav"
        write_pcm(raw, body, OUT_SR, 2)
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", str(raw), "-c:a", "adpcm_ima_wav",
                        "-fflags", "+bitexact", str(path)], check=True)


if __name__ == "__main__":
    kit.rng = np.random.default_rng(zlib.crc32(echo_neon.__name__.encode()))
    bake(echo_neon)
