#!/usr/bin/env python3
"""Bakes the death sounds of Echo Runner and Orbit Hop.

    pip install numpy scipy
    python3 tools/bake_death_sounds.py

Synthesized here with the toolkit of bake_sounds.py. Output:
    app/src/main/assets/sfx/arcade/*.wav    mono, 22050 Hz, as bake_sounds.write_effect
"""
import zlib

import numpy as np
from scipy.signal import resample_poly

import bake_sounds as kit
from bake_sounds import (ASSETS, OUT_SR, SR, bell, drive, env, grains, highpass, lowpass, mix,
                         moving_band, noise, reverb, samples, saw, sine, square, swell, thump,
                         write_effect)


def echoes(x, delay, count, fall, tone):
    """Repeats that grow quieter and duller."""
    layers = [(x, 1.0)]
    for i in range(1, count + 1):
        layers.append((lowpass(x, tone / i), fall ** i, delay * i))
    return mix(*layers)


def echo_shatter():
    """Hit a wall: a hard break, the floor drops out, and the world echoes it."""
    hit = mix((env(highpass(noise(0.09), 1800), 0.001, 0.022), 0.8),
              (drive(thump(190, 45, 0.45, 0.13), 2.2), 1.0),
              (grains(0.35, 46, 1800, 7500, 0.018, 1.8), 0.55))
    voice = env(lowpass(square(440, 0.22, 208), 2600), 0.003, 0.09)
    tail = echoes(voice, 0.19, 4, 0.55, 3600)
    sub = env(sine(98, 1.1, 36, 0.7), 0.01, 0.42)
    return reverb(mix((hit, 1.0), (tail, 0.4, 0.05), (sub, 0.55, 0.04)), 0.7, 0.22)


def echo_fall():
    """Down a pit: the air rushes away, then something lands far below."""
    wind = swell(moving_band(noise(0.75), 2600, 180, 0.7), 0.25, 1.2)
    tone = env(sine(620, 0.75, 90, 0.8), 0.02, 0.36)
    drop = echoes(mix((wind, 0.9), (tone, 0.35)), 0.14, 2, 0.4, 2400)
    land = mix((thump(120, 38, 0.5, 0.14), 1.0),
               (env(lowpass(noise(0.3), 700), 0.002, 0.07), 0.7))
    return reverb(mix((drop, 0.8), (land, 0.9, 0.72)), 1.1, 0.3, 2600)


def orbit_nova():
    """The supernova arrives: a roar that swallows the ship and burns out."""
    roar = swell(drive(lowpass(noise(1.7), 900), 2.5), 0.16, 1.4)
    boom = drive(thump(130, 30, 1.4, 0.45), 1.8)
    crackle = grains(1.4, 90, 900, 6000, 0.014, 1.5)
    drone = env(lowpass(mix((saw(73.4, 1.6, 55), 0.5), (saw(74.6, 1.6, 55.8), 0.5)), 700), 0.08, 0.6)
    return reverb(mix((roar, 0.8), (boom, 1.0, 0.1), (crackle, 0.35, 0.12), (drone, 0.45)), 1.0, 0.25)


def orbit_swallow():
    """A black hole: everything bends down and in, snaps shut, then silence."""
    length = 0.85
    pull = mix((sine(520, length, 34, 0.55), 0.6), (sine(527, length, 36, 0.55), 0.5),
               (moving_band(noise(length), 3400, 90, 0.5), 0.5))
    pull *= np.linspace(0.15, 1.0, len(pull)) ** 1.5
    pull = env(pull, 0.05, None, 0.015)
    shut = mix((thump(85, 27, 0.9, 0.3), 1.0), (env(lowpass(noise(0.12), 1200), 0.001, 0.025), 0.5))
    return mix((pull, 0.75), (reverb(shut, 1.0, 0.3, 1200), 1.0, length + 0.05))


def orbit_lost():
    """Drifting away: a ship's beacon, lower and fainter each time."""
    beacon = [(bell(f, 0.5, 0.14, 2.0, 0.8), g, t)
              for f, g, t in ((880, 0.7, 0.0), (698, 0.48, 0.36), (587, 0.32, 0.74), (440, 0.2, 1.16))]
    pad = sum(sine(f, 2.0, f * 0.94) for f in (146.8, 174.6, 220.0)) / 3
    pad = swell(pad, 0.2, 1.3)
    return reverb(mix(*beacon, (pad, 0.55)), 1.6, 0.45, 3200)


SOUNDS = (echo_shatter, echo_fall, orbit_nova, orbit_swallow, orbit_lost)


def main():
    for build in SOUNDS:
        name = build.__name__
        kit.rng = np.random.default_rng(zlib.crc32(name.encode()))  # each sound stands alone
        x = highpass(build(), 30)
        loud = np.nonzero(np.abs(x) > np.max(np.abs(x)) * 0.006)[0]
        x = x[:loud[-1] + 1]
        fade = min(samples(0.08), len(x))
        x[-fade:] *= np.linspace(1, 0, fade)
        x = resample_poly(x, 1, SR // OUT_SR)
        x *= 10 ** (-4.5 / 20) / np.max(np.abs(x))
        write_effect(ASSETS / f"sfx/arcade/{name}.wav", x, OUT_SR)
        print(f"{name}: {len(x) / OUT_SR:.2f} s, rms {20 * np.log10(np.sqrt(np.mean(x ** 2))):.1f} dB")


if __name__ == "__main__":
    main()
