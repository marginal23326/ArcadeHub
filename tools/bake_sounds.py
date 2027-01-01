#!/usr/bin/env python3
"""Bakes Emberdeep's music and sound effects. Run after changing a sound.

    apt install fluidsynth fluid-soundfont-gm ffmpeg
    pip install numpy scipy
    python3 tools/bake_sounds.py [name ...]     # no names: everything

Effects are synthesized here. Music and jingles are written here as notes and
played through the FluidR3 GM instrument samples (MIT licence, see
assets/licenses). Outputs:
    app/src/main/assets/sfx/ember/*.wav    mono, 22050 Hz, IMA ADPCM (see write_effect)
    app/src/main/assets/music/*.ogg        Ogg Vorbis stereo, 22050 Hz, loops
"""
import re
import struct
import subprocess
import sys
import tempfile
import wave
import zlib
from pathlib import Path

import numpy as np
from scipy.signal import butter, fftconvolve, resample_poly, sosfilt

ROOT = Path(__file__).resolve().parent.parent
ASSETS = ROOT / "app/src/main/assets"
SOUNDFONT = "/usr/share/sounds/sf2/FluidR3_GM.sf2"
SR = 44100
OUT_SR = 22050

rng = np.random.default_rng(1)


# --- Synthesis toolkit -------------------------------------------------------

def samples(seconds):
    return int(seconds * SR)


def time(seconds):
    return np.arange(samples(seconds)) / SR


def sweep(f0, f1, seconds, curve=1.0):
    """Phase of a tone gliding from f0 to f1 Hz (exponential in pitch)."""
    k = np.linspace(0.0, 1.0, samples(seconds)) ** curve
    return 2 * np.pi * np.cumsum(f0 * (f1 / f0) ** k) / SR


def sine(f0, seconds, f1=None, curve=1.0):
    return np.sin(sweep(f0, f1 or f0, seconds, curve))


def saw(f0, seconds, f1=None, curve=1.0):
    return ((sweep(f0, f1 or f0, seconds, curve) / (2 * np.pi)) % 1.0) * 2 - 1


def square(f0, seconds, f1=None, curve=1.0):
    return np.tanh(np.sin(sweep(f0, f1 or f0, seconds, curve)) * 4)


def fm(freq, seconds, ratio, depth, depth_end=0.0, f1=None):
    carrier = sweep(freq, f1 or freq, seconds)
    index = np.linspace(depth, depth_end, len(carrier))
    return np.sin(carrier + index * np.sin(carrier * ratio))


def noise(seconds):
    return rng.uniform(-1.0, 1.0, samples(seconds))


def filtered(x, kind, freq, order=2):
    return sosfilt(butter(order, freq, kind, fs=SR, output="sos"), x)


def lowpass(x, freq, order=2):
    return filtered(x, "lowpass", freq, order)


def highpass(x, freq, order=2):
    return filtered(x, "highpass", freq, order)


def bandpass(x, lo, hi, order=2):
    return filtered(x, "bandpass", [lo, hi], order)


def moving_band(x, f0, f1, width=0.5, steps=24):
    """Band-passed noise whose centre glides: whooshes."""
    out = np.zeros_like(x)
    window = np.hanning(2 * len(x) // steps + 2)
    hop = len(x) / steps
    for i in range(steps + 1):
        f = f0 * (f1 / f0) ** (i / steps)
        start = int(i * hop - len(window) / 2)
        part = bandpass(x, f * (1 - width / 2), min(f * (1 + width / 2), SR * 0.45))
        a, b = max(start, 0), min(start + len(window), len(x))
        if b > a:
            out[a:b] += part[a:b] * window[a - start:b - start]
    return out


def env(x, attack=0.004, decay=None, release=0.01):
    """Linear attack, then exponential decay (time constant in seconds)."""
    n = len(x)
    e = np.ones(n)
    a = min(samples(attack), n)
    e[:a] = np.linspace(0, 1, a)
    if decay:
        e[a:] = np.exp(-np.arange(n - a) / (decay * SR))
    r = min(samples(release), n)
    if r:
        e[-r:] *= np.linspace(1, 0, r)
    return x * e


def swell(x, peak=0.5, power=1.6):
    """Rises to a peak part way through and falls away."""
    k = np.linspace(0, 1, len(x))
    e = np.where(k < peak, (k / peak) ** power, ((1 - k) / (1 - peak)) ** power)
    return x * e


def wobble(x, rate, depth):
    return x * (1 - depth / 2 + depth / 2 * np.sin(2 * np.pi * rate * np.arange(len(x)) / SR))


def mix(*layers):
    """Layers are (signal, gain) or (signal, gain, start seconds)."""
    n = max(len(l[0]) + samples(l[2] if len(l) > 2 else 0) for l in layers)
    out = np.zeros(n)
    for layer in layers:
        start = samples(layer[2]) if len(layer) > 2 else 0
        out[start:start + len(layer[0])] += layer[0] * layer[1]
    return out


def reverb(x, seconds=0.8, wet=0.3, tone=4500):
    tail = noise(seconds) * np.exp(-time(seconds) * 6.0 / seconds)
    tail = lowpass(tail, tone)
    tail /= np.sqrt(np.sum(tail ** 2))
    wet_signal = fftconvolve(x, tail) * wet
    wet_signal[:len(x)] += x
    return wet_signal


def drive(x, amount):
    return np.tanh(x * amount) / np.tanh(amount)


def grains(seconds, count, lo, hi, length=0.02, falloff=1.0):
    """Scattered tiny impacts: rubble, crackle, shattering."""
    out = np.zeros(samples(seconds + length))
    for _ in range(count):
        at = rng.uniform(0, 1) ** falloff * seconds
        f = rng.uniform(lo, hi)
        g = env(bandpass(noise(length), f * 0.8, min(f * 1.25, SR * 0.45)), 0.001, length / 4)
        s = samples(at)
        out[s:s + len(g)] += g * rng.uniform(0.3, 1.0) * (1 - at / seconds * 0.6)
    return out


def bell(freq, seconds, decay=0.25, ratio=3.51, depth=2.0):
    return env(fm(freq, seconds, ratio, depth, 0.2), 0.002, decay)


def thump(f0, f1, seconds, decay):
    return env(sine(f0, seconds, f1, 0.35), 0.002, decay)


# --- MIDI, for the sampled instruments ---------------------------------------

def render_midi(notes, programs, bpm, length_beats, gain=0.5, room=0.75):
    """notes: (beat, beats, key, velocity, channel). Returns stereo float."""
    tpq = 480
    tempo = round(60_000_000 / bpm)
    events = [(0, 0, b"\xff\x51\x03" + tempo.to_bytes(3, "big"))]
    for channel, program in programs.items():
        if channel != 9:
            events.append((0, 1, bytes([0xC0 | channel, program])))
        events.append((0, 1, bytes([0xB0 | channel, 91, 80])))  # reverb send
    for beat, beats, key, velocity, channel in notes:
        on, off = round(beat * tpq), round((beat + beats) * tpq)
        events.append((on, 3, bytes([0x90 | channel, key, velocity])))
        events.append((max(off - 2, on + 1), 2, bytes([0x80 | channel, key, 0])))
    events.append((round(length_beats * tpq), 4, b"\xff\x2f\x00"))
    events.sort(key=lambda e: (e[0], e[1]))

    track, last = bytearray(), 0
    for tick, _, data in events:
        delta, last = tick - last, tick
        chunk = [delta & 0x7F]
        while delta > 0x7F:
            delta >>= 7
            chunk.append(0x80 | (delta & 0x7F))
        track += bytes(reversed(chunk)) + data

    with tempfile.TemporaryDirectory() as tmp:
        mid, wav = Path(tmp) / "a.mid", Path(tmp) / "a.wav"
        mid.write_bytes(b"MThd" + struct.pack(">IHHH", 6, 0, 1, tpq) +
                        b"MTrk" + struct.pack(">I", len(track)) + track)
        subprocess.run(
            ["fluidsynth", "-ni", "-q", "-F", str(wav), "-r", str(SR), "-g", str(gain),
             "-o", "synth.reverb.active=1", "-o", f"synth.reverb.room-size={room}",
             "-o", "synth.reverb.level=0.7", "-o", "synth.reverb.width=0.9",
             SOUNDFONT, str(mid)], check=True, stdout=subprocess.DEVNULL)
        with wave.open(str(wav)) as w:
            data = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16)
    return data.reshape(-1, 2).astype(np.float64) / 32768.0


def jingle(parts, seconds):
    """parts: (program, [(start s, length s, key, velocity)]). Mono float."""
    programs, notes = {}, []
    for channel, (program, line) in enumerate(parts):
        programs[channel] = program
        notes += [(s, d, k, v, channel) for s, d, k, v in line]
    audio = render_midi(notes, programs, 60, seconds)
    return audio.mean(axis=1)[:samples(seconds)]


def run(keys, step, length, velocity, start=0.0):
    return [(start + i * step, length, k, velocity) for i, k in enumerate(keys)]


# General MIDI programs used below.
CELESTA, GLOCKEN, MUSIC_BOX, VIBES, MARIMBA, BELLS = 8, 9, 10, 11, 12, 14
CELLO, BASS, TREMOLO, PIZZICATO, HARP, TIMPANI = 42, 43, 44, 45, 46, 47
STRINGS, SLOW_STRINGS, CHOIR, OOHS, BRASS, HORN = 48, 49, 52, 53, 61, 60
FLUTE, OCARINA, WARM_PAD, CHOIR_PAD, BOWED_PAD, HALO_PAD = 73, 79, 89, 91, 92, 94
KALIMBA, TAIKO, REVERSE_CYMBAL = 108, 116, 119


# --- Effects ------------------------------------------------------------------

SOUNDS = {}  # name -> (builder, peak dBFS)


def sound(name, peak=-4.0):
    def register(builder):
        SOUNDS[name] = (builder, peak)
        return builder
    return register


def step(f):
    return mix((env(bandpass(noise(0.07), f, f * 3), 0.002, 0.014), 1.0),
               (thump(f * 0.5, f * 0.25, 0.06, 0.015), 0.5))


sound("step1", -12)(lambda: step(380))
sound("step2", -12)(lambda: step(470))
sound("step3", -12)(lambda: step(330))


@sound("jump", -9)
def _():
    return mix((env(sine(240, 0.16, 520, 0.6), 0.008, 0.06), 0.7),
               (swell(moving_band(noise(0.16), 700, 2200), 0.3), 0.8))


@sound("wingbeat", -7)
def _():
    flap = swell(moving_band(noise(0.14), 500, 1500, 0.9), 0.35)
    return mix((flap, 1.0), (flap, 0.8, 0.09), (bell(1175, 0.3, 0.09), 0.18))


@sound("land", -9)
def _():
    return mix((thump(150, 55, 0.14, 0.04), 1.0), (env(lowpass(noise(0.1), 900), 0.002, 0.025), 0.7))


@sound("slide", -18)
def _():
    return swell(mix((bandpass(noise(0.22), 900, 3200), 0.7), (grains(0.18, 14, 1500, 4000), 0.6)), 0.4)


@sound("drop", -12)
def _():
    return env(sine(330, 0.12, 180), 0.006, 0.045)


@sound("dash", -6)
def _():
    return mix((swell(moving_band(noise(0.3), 3500, 600, 0.8), 0.18), 1.0),
               (swell(sine(520, 0.22, 190), 0.2), 0.25),
               (grains(0.24, 18, 2500, 6000, 0.012), 0.25))


@sound("dive", -8)
def _():
    return mix((swell(saw(700, 0.24, 130), 0.55), 0.35), (swell(moving_band(noise(0.24), 2600, 400), 0.6), 1.0))


@sound("slam", -1.5)
def _():
    return reverb(mix((thump(130, 32, 0.5, 0.14), 1.0), (env(lowpass(noise(0.3), 500), 0.001, 0.07), 1.0),
                      (grains(0.35, 30, 200, 1800, 0.03, 1.8), 0.6)), 0.6, 0.18)


@sound("hurt", -4)
def _():
    voice = env(square(440, 0.24, 150, 0.6), 0.003, 0.09)
    return mix((lowpass(voice, 2400), 0.6), (env(bandpass(noise(0.1), 800, 3500), 0.001, 0.03), 0.9),
               (thump(180, 60, 0.18, 0.05), 0.8))


@sound("death", -3)
def _():
    hiss = env(highpass(noise(1.4), 2500), 0.02, 0.35)
    puff = env(lowpass(noise(0.5), 700), 0.005, 0.12)
    fall = jingle([(MUSIC_BOX, run([81, 76, 72, 69, 64], 0.17, 0.6, 85)),
                   (SLOW_STRINGS, [(0.0, 1.6, 45, 70), (0.0, 1.6, 52, 60)])], 2.2)
    return mix((hiss, 0.22), (puff, 0.6), (fall, 1.6, 0.1))


@sound("respawn", -7)
def _():
    flare = swell(moving_band(noise(0.7), 300, 2400, 0.9), 0.7)
    notes = jingle([(CELESTA, run([69, 76, 81, 88], 0.09, 0.8, 80, 0.3))], 1.6)
    return mix((flare, 0.5), (notes, 1.4))


@sound("heal_charge", -12)
def _():
    hum = mix((sine(220, 0.62, 440), 0.5), (sine(330, 0.62, 660), 0.35), (grains(0.6, 26, 3000, 7000, 0.01), 0.5))
    return swell(wobble(hum, 14, 0.5), 0.85, 1.0)


@sound("heal", -6)
def _():
    return jingle([(HARP, run([72, 76, 79, 84], 0.05, 0.6, 90)), (CELESTA, [(0.16, 0.8, 91, 70)])], 1.0)


@sound("recall_charge", -10)
def _():
    hum = mix((sine(150, 1.42, 600, 1.6), 0.6), (sine(226, 1.42, 904, 1.6), 0.4),
              (moving_band(noise(1.42), 400, 3500, 0.6), 0.5))
    return swell(wobble(hum, 9, 0.6), 0.92, 1.0)


@sound("recall", -6)
def _():
    return reverb(mix((swell(moving_band(noise(0.45), 4000, 300), 0.15), 0.8),
                      (bell(660, 0.6, 0.2), 0.5), (bell(990, 0.6, 0.16), 0.4, 0.04)), 1.0, 0.4)


# Weapons. They repeat endlessly, so they are short and kept low.

@sound("slash", -11)
def _():
    return mix((swell(moving_band(noise(0.13), 1800, 6500, 0.7), 0.35), 1.0),
               (env(sine(3100, 0.1, 2400), 0.02, 0.03), 0.08))


@sound("bolt", -12)
def _():
    return mix((env(sine(900, 0.16, 300, 0.5), 0.003, 0.05), 0.5),
               (swell(moving_band(noise(0.16), 2400, 800), 0.15), 0.9))


@sound("firefly", -15)
def _():
    return mix((env(highpass(noise(0.06), 4000), 0.001, 0.012), 0.8), (bell(2350, 0.1, 0.025), 0.4))


@sound("frost", -9)
def _():
    ice = mix(*[(bell(f, 0.45, 0.1, 2.76, 1.2), 0.3, i * 0.022) for i, f in enumerate([2093, 2637, 3136, 2349, 3520])])
    return mix((ice, 1.0), (swell(highpass(noise(0.35), 3500), 0.2), 0.35))


@sound("zap", -10)
def _():
    arc = square(1500, 0.16, 90, 0.4) * (noise(0.16) > -0.2)
    return mix((env(highpass(arc, 700), 0.001, 0.05), 0.6), (grains(0.13, 22, 2000, 8000, 0.006), 0.8))


@sound("bomb_throw", -12)
def _():
    return mix((swell(moving_band(noise(0.18), 400, 1100), 0.5), 0.9), (env(sine(160, 0.12, 260), 0.01, 0.05), 0.5))


@sound("explosion", -5)
def _():
    body = drive(env(lowpass(noise(0.45), 1100), 0.002, 0.1), 2.0)
    return reverb(mix((body, 0.9), (thump(110, 38, 0.35, 0.1), 0.9), (grains(0.3, 26, 800, 5000, 0.015, 1.6), 0.4)),
                  0.5, 0.15)


# Powers.

@sound("flare", -1.5)
def _():
    roar = swell(moving_band(noise(1.0), 250, 3200, 1.0), 0.18, 1.3)
    chord = jingle([(BRASS, [(0, 0.7, 50, 90), (0, 0.7, 57, 80), (0, 0.7, 62, 80)]),
                    (CHOIR, [(0, 0.9, 69, 90), (0, 0.9, 74, 90)])], 1.4)
    return reverb(mix((thump(90, 30, 0.8, 0.25), 1.0), (drive(roar, 1.8), 0.8), (chord, 1.2),
                      (grains(0.8, 40, 2000, 7000, 0.012, 1.4), 0.3)), 1.0, 0.25)


@sound("ward", -7)
def _():
    shell = mix((swell(sine(180, 0.55, 520), 0.6), 0.5), (swell(sine(272, 0.55, 785), 0.6), 0.35),
                (bell(880, 0.7, 0.22, 2.0, 1.4), 0.5, 0.18))
    return reverb(shell, 0.7, 0.3)


@sound("ward_break", -4)
def _():
    shards = mix(*[(bell(f, 0.3, 0.06, 2.41, 3.0), 0.25, rng.uniform(0, 0.07)) for f in [1320, 1760, 2210, 2880, 990]])
    return mix((shards, 1.0), (env(highpass(noise(0.18), 2000), 0.001, 0.04), 0.8), (thump(200, 80, 0.2, 0.05), 0.6))


@sound("hush", -5)
def _():
    suck = swell(moving_band(noise(0.9), 5000, 200, 0.7), 0.12)
    toll = jingle([(BELLS, [(0, 2.0, 52, 80)]), (HALO_PAD, [(0, 1.6, 64, 70), (0, 1.6, 71, 60)])], 2.2)
    ticks = mix(*[(env(bandpass(noise(0.03), 2500, 3500), 0.001, 0.006), 0.6 - i * 0.1, i * (0.12 + i * 0.05))
                  for i in range(5)])
    return mix((suck, 0.7), (toll, 1.2), (ticks, 0.7), (thump(120, 35, 0.6, 0.2), 0.6))


@sound("hush_end", -10)
def _():
    return mix((swell(moving_band(noise(0.45), 300, 3500), 0.9), 0.8),
               (env(bandpass(noise(0.04), 2500, 3500), 0.001, 0.008), 1.0, 0.44))


@sound("lance", -2)
def _():
    core = mix((saw(110, 0.55, 82), 0.5), (saw(111.7, 0.55, 83), 0.5), (saw(221, 0.55, 165), 0.3))
    beam = env(mix((lowpass(core, 2600), 1.0), (bandpass(noise(0.55), 1200, 6000), 0.7)), 0.004, 0.2)
    zing = env(sine(2400, 0.35, 700, 0.5), 0.002, 0.09)
    return reverb(mix((drive(beam, 2.0), 0.9), (zing, 0.35), (thump(140, 40, 0.3, 0.08), 0.8)), 0.8, 0.25)


@sound("denied", -10)
def _():
    buzz = env(lowpass(square(150, 0.07), 900), 0.004, 0.05)
    return mix((buzz, 1.0), (buzz, 0.8, 0.09))


# Creatures.

@sound("hit", -11)
def _():
    return mix((env(bandpass(noise(0.07), 700, 2600), 0.001, 0.016), 1.0), (thump(260, 110, 0.08, 0.022), 0.8))


@sound("skitter", -18)
def _():
    click = env(bandpass(noise(0.015), 2600, 5200), 0.001, 0.003)
    return mix(*[(click, 0.6 + 0.4 * (i % 2), i * 0.045) for i in range(6)])


@sound("hop", -12)
def _():
    return mix((env(sine(130, 0.17, 340, 0.7), 0.006, 0.06), 0.9), (env(lowpass(noise(0.05), 1400), 0.002, 0.012), 0.5))


@sound("swoop", -12)
def _():
    screech = env(fm(1900, 0.24, 0.51, 5.0, 2.0, 2700), 0.02, 0.09)
    flaps = mix(*[(swell(bandpass(noise(0.06), 400, 1800), 0.4), 1.0, i * 0.075) for i in range(3)])
    return mix((screech, 0.3), (flaps, 0.9))


@sound("spit", -9)
def _():
    gulp = env(sine(520, 0.1, 140, 0.5), 0.004, 0.035)
    return mix((gulp, 0.8), (env(bandpass(noise(0.14), 900, 4000), 0.012, 0.035), 0.9, 0.04))


@sound("splat", -13)
def _():
    return mix((env(lowpass(noise(0.14), 1800), 0.001, 0.028), 1.0), (grains(0.1, 8, 600, 2500), 0.5))


@sound("growl", -7)
def _():
    rumble = wobble(mix((saw(70, 0.55, 105), 1.0), (saw(73, 0.55, 109), 0.8)), 27, 0.9)
    return swell(mix((lowpass(rumble, 700), 1.0), (bandpass(noise(0.55), 200, 900), 0.4)), 0.8, 1.0)


@sound("rush", -8)
def _():
    hooves = mix(*[(thump(120, 60, 0.07, 0.02), 1.0 - i * 0.08, i * 0.09) for i in range(7)])
    return mix((hooves, 1.0), (swell(moving_band(noise(0.6), 300, 1000), 0.3), 0.5))


@sound("wisp", -14)
def _():
    cry = mix((fm(760, 0.8, 1.01, 1.5, 1.5, 620), 0.6), (sine(1145, 0.8, 930), 0.3))
    return reverb(swell(wobble(cry, 7, 0.7), 0.4, 1.2), 0.8, 0.5)


@sound("die_bug", -8)
def _():
    return mix((grains(0.13, 26, 700, 4500, 0.014, 1.5), 0.9), (thump(230, 70, 0.16, 0.04), 0.8),
               (env(sine(800, 0.1, 200), 0.002, 0.03), 0.3))


@sound("die_flyer", -8)
def _():
    squeak = env(fm(2200, 0.22, 0.5, 3.0, 1.0, 700), 0.002, 0.07)
    return mix((squeak, 0.45), (env(bandpass(noise(0.12), 800, 3000), 0.001, 0.03), 0.8))


@sound("die_plant", -8)
def _():
    wet = env(lowpass(noise(0.25), 1500), 0.002, 0.06)
    return mix((wet, 1.0), (env(sine(300, 0.22, 80, 0.5), 0.003, 0.07), 0.7), (grains(0.16, 12, 400, 1600, 0.03), 0.6))


@sound("die_wisp", -9)
def _():
    sigh = env(fm(900, 0.5, 1.5, 2.0, 0.0, 250), 0.004, 0.14)
    return reverb(mix((sigh, 0.7), (swell(highpass(noise(0.35), 3000), 0.15), 0.3)), 0.8, 0.45)


@sound("die_elite", -6)
def _():
    return reverb(mix((thump(150, 40, 0.45, 0.12), 1.0), (grains(0.3, 30, 500, 3500, 0.02, 1.5), 0.6),
                      (bell(523, 0.6, 0.2), 0.35, 0.05), (bell(784, 0.6, 0.18), 0.3, 0.12)), 0.6, 0.25)


# Guardians.

@sound("roar_bramble", -2.5)
def _():
    creak = square(46, 1.5, 62) * (lowpass(noise(1.5), 30) * 4 + 1)
    throat = wobble(mix((saw(84, 1.5, 58), 1.0), (saw(126, 1.5, 90), 0.6)), 19, 0.8)
    return reverb(mix((swell(lowpass(drive(throat, 2.5), 900), 0.3, 1.0), 1.0),
                      (swell(bandpass(creak, 300, 2200), 0.5), 0.5),
                      (grains(1.2, 60, 500, 2500, 0.03), 0.35)), 1.2, 0.35)


@sound("roar_prism", -3)
def _():
    chord = mix(*[(swell(wobble(fm(f, 1.6, 2.0, 1.2, 0.4), 5 + i, 0.4), 0.45), 0.28)
                  for i, f in enumerate([330, 466, 622, 932, 1245])])
    shimmer = grains(1.2, 70, 3000, 8000, 0.015)
    return reverb(mix((chord, 1.0), (shimmer, 0.35), (bell(1661, 1.0, 0.35), 0.3, 0.6)), 1.6, 0.5, 7000)


@sound("roar_forge", -2)
def _():
    clang = mix(*[(bell(f, 1.2, 0.3, 1.41, 4.0), 0.3) for f in [147, 221, 311]])
    bellow = wobble(mix((saw(55, 1.4, 74), 1.0), (square(37, 1.4, 49), 0.7)), 13, 0.6)
    return reverb(mix((clang, 1.0), (swell(lowpass(drive(bellow, 3.0), 700), 0.45, 1.0), 1.0, 0.15),
                      (thump(90, 30, 0.6, 0.2), 0.9)), 1.2, 0.3)


@sound("roar_snuffer", -2.5)
def _():
    breath = swell(moving_band(noise(2.0), 1400, 180, 0.9), 0.55)
    void = mix((fm(65, 2.0, 1.414, 4.0, 6.0, 41), 1.0), (sine(33, 2.0, 27), 0.8))
    voices = jingle([(CHOIR, [(0, 1.7, 40, 100), (0, 1.7, 41, 90), (0.2, 1.5, 58, 70)])], 2.4)
    return reverb(mix((breath, 0.7), (swell(void, 0.4, 1.0), 0.8), (voices, 1.6)), 1.6, 0.45, 3000)


@sound("boss_hit", -10)
def _():
    return mix((thump(210, 75, 0.14, 0.035), 1.0), (env(bandpass(noise(0.08), 1000, 3800), 0.001, 0.018), 0.6),
               (bell(410, 0.12, 0.03, 1.41, 2.5), 0.3))


@sound("boss_die", -1.5)
def _():
    booms = mix(*[(thump(120, 30, 0.6, 0.16), 0.9, t) for t in [0.0, 0.28, 0.5, 0.95]])
    fire = env(moving_band(noise(1.8), 2500, 200, 1.0), 0.01, 0.55)
    return reverb(mix((booms, 1.0), (fire, 0.7), (grains(1.5, 90, 600, 5000, 0.02, 1.3), 0.45),
                      (swell(sine(200, 1.3, 1400, 2.0), 0.9), 0.2)), 1.4, 0.3)


@sound("rumble", -12)
def _():
    return swell(mix((lowpass(noise(0.45), 260), 1.6), (grains(0.4, 16, 150, 700, 0.03), 0.6)), 0.7, 1.0)


@sound("root", -7)
def _():
    crack = env(bandpass(noise(0.1), 900, 3500), 0.001, 0.02)
    return mix((crack, 0.8), (grains(0.16, 18, 300, 2000, 0.025, 1.6), 0.8), (thump(180, 60, 0.18, 0.045), 0.8),
               (env(saw(90, 0.2, 220, 0.5), 0.01, 0.06), 0.2))


@sound("whip_warn", -10)
def _():
    creak = square(70, 0.6, 150) * (lowpass(noise(0.6), 40) * 4 + 1)
    return swell(bandpass(creak, 400, 2400), 0.85, 1.0)


@sound("whip", -6)
def _():
    lash = swell(moving_band(noise(0.45), 500, 3200, 0.8), 0.7)
    snap = env(highpass(noise(0.05), 1800), 0.001, 0.008)
    return mix((lash, 1.0), (snap, 1.0, 0.31))


@sound("pod", -10)
def _():
    return mix((env(sine(210, 0.14, 480, 0.5), 0.004, 0.045), 0.9), (env(lowpass(noise(0.08), 2000), 0.002, 0.02), 0.5))


@sound("pod_burst", -7)
def _():
    return mix((env(lowpass(noise(0.2), 2600), 0.001, 0.045), 0.9), (thump(240, 70, 0.2, 0.05), 0.8),
               (grains(0.18, 16, 1200, 4500, 0.012, 1.4), 0.6))


@sound("beam_charge", -8)
def _():
    whine = mix((sine(300, 1.0, 1900, 1.8), 0.4), (sine(452, 1.0, 2860, 1.8), 0.25),
                (moving_band(noise(1.0), 600, 5000, 0.5), 0.6))
    return swell(wobble(whine, 18, 0.5), 0.94, 1.2)


@sound("beam", -9)
def _():
    tone = mix(*[(sine(f, 4.0), g) for f, g in [(523, 0.3), (527, 0.3), (784, 0.2), (1571, 0.1), (131, 0.3)]])
    hiss = bandpass(noise(4.0), 2500, 7000)
    body = wobble(mix((tone, 1.0), (hiss, 0.25)), 11, 0.3)
    return env(mix((body, 1.0), (env(highpass(noise(0.3), 1500), 0.001, 0.08), 0.9)), 0.02, None, 0.4)


@sound("crystal_warn", -15)
def _():
    return reverb(bell(2794, 0.25, 0.07, 2.0, 0.8), 0.5, 0.4, 8000)


@sound("crystal_hit", -10)
def _():
    shards = mix(*[(bell(rng.uniform(1800, 4200), 0.22, 0.04, 2.41, 2.5), 0.3, rng.uniform(0, 0.04)) for _ in range(5)])
    return mix((shards, 1.0), (env(highpass(noise(0.08), 3000), 0.001, 0.016), 0.7), (thump(300, 120, 0.08, 0.02), 0.4))


@sound("shard", -13)
def _():
    return mix((bell(1568, 0.18, 0.05, 1.5, 1.5), 0.6), (swell(moving_band(noise(0.12), 5000, 2000), 0.2), 0.5))


@sound("mirror", -7)
def _():
    split = mix((sine(880, 0.7, 1320), 0.3), (sine(880, 0.7, 660), 0.3), (sine(880, 0.7, 932), 0.25))
    return reverb(mix((swell(wobble(split, 24, 0.7), 0.3), 1.0), (grains(0.5, 30, 3000, 8000, 0.012), 0.3)), 1.0, 0.4, 7000)


@sound("sweep", -7)
def _():
    hum = mix((sine(392, 0.9), 0.3), (sine(587, 0.9), 0.2))
    return mix((swell(moving_band(noise(0.9), 500, 2600, 0.6), 0.75), 0.9), (swell(wobble(hum, 16, 0.6), 0.75), 0.8))


@sound("leap", -8)
def _():
    return mix((env(saw(60, 0.3, 190, 0.6), 0.02, 0.12), 0.35), (swell(moving_band(noise(0.35), 300, 1600), 0.3), 1.0),
               (bell(196, 0.3, 0.08, 1.41, 3.0), 0.35))


@sound("quake", -1.5)
def _():
    anvil = mix((bell(131, 0.9, 0.22, 1.41, 5.0), 0.5), (bell(233, 0.7, 0.16, 1.73, 3.0), 0.3))
    return reverb(mix((thump(100, 27, 0.8, 0.22), 1.1), (env(lowpass(noise(0.6), 380), 0.001, 0.16), 1.2),
                      (anvil, 0.6), (grains(0.7, 50, 150, 1500, 0.035, 1.5), 0.55)), 0.9, 0.2)


@sound("fire_wave", -8)
def _():
    fire = mix((swell(moving_band(noise(1.3), 1400, 500, 1.0), 0.25, 1.0), 1.0), (grains(1.2, 80, 1800, 6500, 0.008), 0.5))
    return wobble(fire, 12, 0.3)


@sound("anvil", -9)
def _():
    return mix((bell(294, 0.3, 0.08, 1.41, 4.0), 0.5), (swell(moving_band(noise(0.25), 400, 1500), 0.4), 0.9))


@sound("sizzle", -8)
def _():
    hiss = env(highpass(noise(1.1), 3000), 0.003, 0.3)
    return mix((hiss, 0.5), (grains(1.0, 60, 2000, 7000, 0.008, 1.3), 0.6), (thump(160, 50, 0.2, 0.05), 0.8),
               (bell(220, 0.4, 0.1, 1.41, 3.5), 0.35))


@sound("magnet", -7)
def _():
    hum = mix((square(55, 1.7, 110, 1.5), 0.4), (saw(56, 1.7, 112, 1.5), 0.4), (sine(220, 1.7, 880, 2.0), 0.3))
    throb = np.sin(sweep(4, 22, 1.7)) * 0.4 + 0.6
    return env(lowpass(hum, 1800) * throb * np.linspace(0.3, 1.0, samples(1.7)), 0.05, None, 0.05)


@sound("magnet_burst", -3)
def _():
    return reverb(mix((thump(150, 35, 0.5, 0.14), 1.0), (env(moving_band(noise(0.5), 3000, 200, 1.0), 0.002, 0.13), 1.0),
                      (env(square(1200, 0.2, 80, 0.4), 0.001, 0.06), 0.25)), 0.7, 0.25)


@sound("orb", -10)
def _():
    voice = fm(180, 0.45, 2.5, 6.0, 1.0, 320)
    return reverb(swell(wobble(voice, 14, 0.6), 0.35, 1.2), 0.6, 0.4, 3000)


@sound("dark_beam", -8)
def _():
    drone = mix(*[(saw(f, 4.0), g) for f, g in [(55, 0.4), (55.6, 0.4), (82.4, 0.3), (116.5, 0.2)]])
    rasp = bandpass(noise(4.0), 500, 2200)
    body = wobble(mix((lowpass(drone, 1100), 1.0), (rasp, 0.35), (sine(58, 4.0), 0.5)), 7, 0.45)
    return env(mix((body, 1.0), (thump(120, 40, 0.4, 0.12), 1.0)), 0.02, None, 0.4)


@sound("shadow_warn", -13)
def _():
    return swell(mix((fm(98, 0.55, 1.414, 1.0, 5.0, 147), 1.0), (moving_band(noise(0.55), 200, 1400), 0.6)), 0.9, 1.0)


@sound("shadow_spike", -7)
def _():
    stab = env(fm(420, 0.25, 1.414, 7.0, 0.5, 110), 0.001, 0.07)
    return mix((stab, 0.6), (env(bandpass(noise(0.12), 1500, 5000), 0.001, 0.025), 0.8), (thump(140, 45, 0.2, 0.06), 0.7))


@sound("tide", -8)
def _():
    wash = swell(moving_band(noise(1.5), 250, 1100, 1.0), 0.4, 1.0)
    moan = swell(wobble(fm(72, 1.5, 1.5, 2.0, 3.0, 96), 6, 0.5), 0.45)
    return mix((wash, 1.0), (moan, 0.45))


@sound("plummet", -8)
def _():
    return mix((swell(sine(1100, 0.55, 90, 0.7), 0.6), 0.4), (swell(moving_band(noise(0.55), 3500, 250), 0.8), 0.9))


@sound("void_burst", -2.5)
def _():
    gulp = env(fm(90, 0.9, 1.414, 9.0, 0.0, 30), 0.002, 0.25)
    return reverb(mix((thump(95, 28, 0.7, 0.2), 1.0), (gulp, 0.8), (env(lowpass(noise(0.6), 900), 0.001, 0.14), 0.8)),
                  1.2, 0.35, 3000)


# The world.

@sound("lantern", -5)
def _():
    whoomph = swell(moving_band(noise(0.45), 250, 1400, 1.0), 0.3)
    notes = jingle([(MUSIC_BOX, run([69, 76, 81, 84], 0.11, 1.2, 85, 0.12)),
                    (WARM_PAD, [(0.1, 1.4, 57, 70), (0.1, 1.4, 64, 60)])], 2.2)
    return mix((whoomph, 0.45), (notes, 1.5))


@sound("rest", -7)
def _():
    return jingle([(HARP, run([57, 64, 69, 72, 76], 0.08, 1.2, 75)), (WARM_PAD, [(0, 1.6, 57, 65), (0, 1.6, 60, 55)])], 2.4)


@sound("chest", -6)
def _():
    creak = env(bandpass(square(95, 0.22, 170) * (lowpass(noise(0.22), 60) * 4 + 1), 500, 2500), 0.02, 0.1)
    notes = jingle([(CELESTA, run([76, 79, 83, 88], 0.07, 0.8, 90))], 1.4)
    return mix((creak, 0.25), (thump(180, 90, 0.1, 0.03), 0.4), (notes, 1.4, 0.18))


@sound("ability", -3)
def _():
    return jingle([(HARP, run([57, 60, 64, 69, 72, 76, 81], 0.07, 1.6, 90)),
                   (BRASS, [(0.55, 1.6, 57, 70), (0.55, 1.6, 64, 70), (0.55, 1.6, 69, 75)]),
                   (CHOIR, [(0.55, 2.0, 72, 75), (0.55, 2.0, 76, 75)]),
                   (GLOCKEN, run([81, 84, 88, 93], 0.14, 1.0, 80, 0.55))], 3.4)


@sound("ember", -3)
def _():
    return jingle([(HORN, [(0, 0.32, 57, 85), (0.34, 0.32, 60, 85), (0.68, 0.32, 64, 90), (1.02, 1.6, 69, 100)]),
                   (STRINGS, [(1.02, 1.8, 57, 80), (1.02, 1.8, 64, 80), (1.02, 1.8, 72, 80)]),
                   (TIMPANI, [(1.02, 0.8, 45, 100)]),
                   (GLOCKEN, run([76, 81, 88], 0.1, 0.9, 75, 1.1))], 3.6)


@sound("break", -5)
def _():
    return reverb(mix((thump(160, 55, 0.25, 0.07), 0.8), (env(bandpass(noise(0.15), 500, 3000), 0.001, 0.035), 0.9),
                      (grains(0.45, 45, 250, 2600, 0.03, 1.7), 0.8)), 0.5, 0.2)


@sound("seal", -3)
def _():
    grind = swell(mix((lowpass(noise(2.0), 420), 1.0), (grains(1.8, 80, 200, 1200, 0.04), 0.5)), 0.5, 0.7)
    toll = jingle([(BELLS, [(0.9, 2.2, 45, 100), (1.3, 2.0, 52, 80)]), (CHOIR, [(0.9, 2.0, 57, 85), (0.9, 2.0, 64, 75)])], 3.4)
    return mix((grind, 0.9), (toll, 1.5))


@sound("sealed", -10)
def _():
    return reverb(mix((thump(110, 60, 0.3, 0.09), 1.0), (bell(147, 0.6, 0.18, 1.41, 3.0), 0.5)), 0.7, 0.3)


@sound("choice", -8)
def _():
    return jingle([(VIBES, run([69, 74, 81], 0.06, 1.0, 85))], 1.3)


@sound("pick", -6)
def _():
    spark = swell(moving_band(noise(0.35), 800, 5000, 0.7), 0.5)
    return mix((jingle([(CELESTA, run([72, 79, 84, 91], 0.045, 0.7, 95))], 1.0), 1.4), (spark, 0.3))


@sound("glim", -14)
def _():
    return mix((bell(1760, 0.14, 0.035, 2.0, 0.7), 0.7), (bell(2637, 0.12, 0.03, 2.0, 0.5), 0.4, 0.025))


@sound("heart_pickup", -8)
def _():
    return jingle([(KALIMBA, run([72, 79, 84], 0.07, 0.5, 100))], 0.8)


@sound("recover", -6)
def _():
    return jingle([(MUSIC_BOX, run([64, 69, 72, 76, 81], 0.06, 0.9, 90)), (OOHS, [(0, 0.9, 69, 70)])], 1.6)


@sound("region", -13)
def _():
    return jingle([(HARP, run([62, 69, 74, 81], 0.14, 1.6, 65)), (HALO_PAD, [(0, 2.2, 62, 55)])], 3.0)


@sound("victory", -2)
def _():
    theme = [(0.0, 0.45, 69, 95), (0.5, 0.45, 72, 95), (1.0, 0.95, 76, 100), (2.0, 0.45, 74, 90),
             (2.5, 0.45, 76, 90), (3.0, 3.0, 81, 110)]
    return jingle([(HORN, theme), (FLUTE, [(s, d, k + 12, v - 25) for s, d, k, v in theme]),
                   (STRINGS, [(0, 1.9, 57, 80), (0, 1.9, 64, 75), (2, 1.0, 55, 80), (2, 1.0, 62, 75),
                              (3, 3.0, 57, 95), (3, 3.0, 64, 90), (3, 3.0, 73, 90)]),
                   (TIMPANI, [(0, 0.5, 45, 90), (3, 0.4, 40, 90), (3.25, 1.5, 45, 115)]),
                   (HARP, run([57, 61, 64, 69, 73, 76, 81, 85, 88], 0.09, 2.0, 80, 3.0))], 6.8)


# --- Music ------------------------------------------------------------------------
#
# Each piece is a list of notes over `bars` bars of four beats. It is rendered
# twice over and the second pass is kept, so reverb and held notes carry across
# the loop point without a seam.

class Piece:
    def __init__(self, bpm, bars):
        self.bpm, self.bars = bpm, bars
        self.programs, self.notes = {}, []

    def part(self, program, drums=False):
        channel = 9 if drums else next(c for c in range(16) if c != 9 and c not in self.programs)
        self.programs[channel] = program

        def add(beat, beats, key, velocity):
            humanized = int(np.clip(velocity + rng.integers(-4, 5), 1, 127))
            self.notes.append((beat, beats, key, humanized, channel))
        return add


def moss():
    """Mosswood: unhurried, green and a little mysterious. D dorian."""
    p = Piece(66, 16)
    pad, strings, harp, lead, low = (p.part(x) for x in (WARM_PAD, SLOW_STRINGS, HARP, OCARINA, BASS))
    chords = [(38, [62, 65, 69, 76]), (43, [62, 67, 71, 74]), (46, [62, 65, 69, 74]), (45, [60, 64, 67, 72])] * 2 + \
             [(41, [60, 65, 69, 76]), (43, [62, 67, 71, 74]), (38, [62, 65, 69, 76]), (45, [60, 64, 67, 71]),
              (46, [62, 65, 69, 74]), (41, [60, 65, 69, 72]), (43, [58, 62, 67, 70]), (45, [61, 64, 69, 73])]
    for bar, (root, tones) in enumerate(chords):
        at = bar * 4
        for k in tones[:3]:
            pad(at, 4.1, k - 12, 46)
        strings(at, 4.1, tones[2], 36)
        low(at, 3.8, root, 52)
        pattern = [0, 1, 2, 3, 2, 1] if bar % 2 == 0 else [0, 2, 1, 3]
        for i, n in enumerate(pattern):
            harp(at + i * 0.5 + (0 if bar % 2 == 0 else i * 0.25), 1.4, tones[n], 50 if i == 0 else 38)
    # The flame's theme, with room to breathe between phrases.
    for beat, beats, key in [(16, 1.5, 69), (17.5, .5, 72), (18, 2, 76), (20, 1, 74), (21, 3, 71),
                             (24, 1.5, 74), (25.5, .5, 72), (26, 2, 69), (28, 3.5, 67),
                             (40, 1.5, 69), (41.5, .5, 72), (42, 2, 77), (44, 1, 76), (45, 3, 74),
                             (48, 1.5, 74), (49.5, .5, 76), (50, 2, 72), (52, 1, 69), (53, 3, 67),
                             (56, 2, 70), (58, 2, 74), (60, 3.6, 73)]:
        lead(beat, beats * 0.96, key, 56)
    return p


def crystal():
    """Crystal Veins: glassy, wide and still. E minor over a slow pulse."""
    p = Piece(60, 16)
    halo, box, vibes, celesta, low = (p.part(x) for x in (HALO_PAD, MUSIC_BOX, VIBES, CELESTA, CELLO))
    chords = [(40, [64, 67, 71, 78]), (36, [64, 67, 71, 76]), (43, [62, 67, 71, 74]), (38, [62, 66, 69, 76])] * 2 + \
             [(45, [60, 64, 69, 71]), (47, [62, 66, 69, 74]), (36, [64, 67, 71, 74]), (47, [63, 66, 71, 75])] * 2
    for bar, (root, tones) in enumerate(chords):
        at = bar * 4
        for k in (tones[0] - 12, tones[2] - 12, tones[3]):
            halo(at, 4.2, k, 42)
        low(at, 3.9, root, 40)
        for i, n in enumerate([0, 2, 1, 3, 2, 3, 1, 2]):
            box(at + i * 0.5, 1.0, tones[n] + 12, 40 if i % 4 == 0 else 28)
        if bar % 4 == 3:  # drips from the roof of the cave
            for i, k in enumerate([95, 91, 88]):
                celesta(at + 2.5 + i * 0.33, 1.0, k, 34 - i * 6)
    for beat, beats, key in [(8, 3, 79), (11, 1, 78), (12, 4, 74), (24, 2, 71), (26, 2, 74), (28, 4, 76),
                             (32, 3, 76), (35, 1, 74), (36, 4, 71), (40, 2, 76), (42, 2, 78), (44, 4, 75),
                             (48, 3, 81), (51, 1, 79), (52, 4, 78), (56, 2, 79), (58, 2, 76), (60, 4, 75)]:
        vibes(beat, beats, key, 58)
    return p


def forge():
    """Ember Forge: heavy heat, a slow hammer somewhere below. C minor."""
    p = Piece(72, 16)
    low, cello, choir, horn, marimba, taiko = (p.part(x) for x in (BASS, CELLO, CHOIR_PAD, HORN, MARIMBA, TAIKO))
    roots = [36, 36, 32, 34, 36, 36, 41, 43] * 2
    tones = {36: [55, 60, 63], 32: [56, 60, 63], 34: [53, 58, 62], 41: [56, 60, 65], 43: [55, 59, 62]}
    for bar, root in enumerate(roots):
        at = bar * 4
        low(at, 3.9, root, 62)
        for k in tones[root]:
            choir(at, 4.1, k, 38)
        for i, step_up in enumerate([0, 0, 7, 0, 8, 7, 3, 5]):
            cello(at + i * 0.5, 0.42, root + 12 + step_up, 52 if i % 4 == 0 else 38)
        taiko(at, 0.5, 41, 66)
        taiko(at + 0.75, 0.5, 41, 40)
        if bar % 2 == 1:
            taiko(at + 2.5, 0.5, 45, 46)
        if bar % 4 == 2:
            for i, k in enumerate([75, 72, 67, 72]):
                marimba(at + 1 + i * 0.75, 0.5, k, 42)
    for beat, beats, key in [(16, 3, 60), (19, 1, 62), (20, 4, 63), (24, 2, 65), (26, 2, 63), (28, 4, 59),
                             (48, 3, 67), (51, 1, 65), (52, 4, 63), (56, 2, 65), (58, 2, 68), (60, 3.5, 67)]:
        horn(beat, beats, key, 60)
    return p


def heart():
    """The Cold Heart: hollow, slow, something not quite dead. B phrygian."""
    p = Piece(54, 12)
    pad, choir, bells, box, low, taiko = (p.part(x) for x in (BOWED_PAD, OOHS, BELLS, MUSIC_BOX, BASS, TAIKO))
    chords = [(35, [59, 62, 66]), (36, [60, 64, 67]), (35, [59, 62, 66]), (33, [57, 60, 64])] * 3
    for bar, (root, tones) in enumerate(chords):
        at = bar * 4
        low(at, 4.0, root, 56)
        for k in tones:
            pad(at, 4.2, k - 12, 44)
        choir(at, 4.0, tones[bar % 3] + 12, 36)
        for beat in (0, 0.45, 2, 2.45):  # a faint heartbeat
            taiko(at + beat, 0.3, 36, 40 if beat % 1 == 0 else 26)
        if bar % 4 == 0:
            bells(at, 6, 47, 56)
    # The flame's theme again, slowed and half forgotten.
    for beat, beats, key in [(10, 1.5, 81), (11.5, .5, 84), (12, 3, 88), (18, 1, 86), (19, 3, 83),
                             (30, 1.5, 81), (31.5, .5, 84), (32, 2, 88), (34, 2, 89), (36, 4, 88),
                             (44, 2, 84), (46, 2, 78)]:
        box(beat, beats, key, 46)
    return p


def battle(p, roots, chord_of, ostinato):
    """The driving floor under a guardian fight."""
    strings, low, brass, timpani = (p.part(x) for x in (STRINGS, BASS, BRASS, TIMPANI))
    drums = p.part(0, drums=True)
    for bar, root in enumerate(roots):
        at = bar * 4
        for i, step_up in enumerate(ostinato):
            strings(at + i * 0.5, 0.3, root + 24 + step_up, 74 if i % 3 == 0 else 54)
        for beat in (0, 1.5, 2, 3):
            low(at + beat, 0.45, root, 86)
        for k in chord_of[root]:
            brass(at, 0.7, k, 70)
            brass(at + 2.5, 0.35, k, 58)
        for beat in (0, 2):
            drums(at + beat, 0.5, 36, 96)
        for beat in (1, 3):
            drums(at + beat, 0.5, 38, 70)
        for i in range(8):
            drums(at + i * 0.5, 0.25, 42, 50 if i % 2 == 0 else 32)
        timpani(at, 0.8, root + 12, 80)
        if bar % 4 == 3:  # a fill into the next phrase
            for i, key in enumerate([50, 50, 47, 47, 45, 45, 43, 43]):
                drums(at + 2 + i * 0.25, 0.25, key, 60 + i * 6)
            timpani(at + 3.5, 0.5, root + 19, 92)
        if bar % 8 == 0:
            drums(at, 2, 49, 78)


def boss():
    """A guardian wakes. D minor, urgent."""
    p = Piece(138, 24)
    roots = [38, 38, 34, 36, 38, 38, 41, 45] * 3
    chords = {38: [50, 53, 57], 34: [46, 50, 53], 36: [48, 52, 55], 41: [53, 57, 60], 45: [49, 52, 57]}
    battle(p, roots, chords, [0, 7, 3, 0, 7, 3, 8, 7])
    horn, choir = p.part(HORN), p.part(CHOIR)
    phrase = [(0, 3, 62), (3, 1, 65), (4, 4, 69), (8, 2, 70), (10, 2, 69), (12, 4, 67),
              (16, 3, 65), (19, 1, 67), (20, 4, 69), (24, 2, 72), (26, 2, 70), (28, 4, 69)]
    for beat, beats, key in phrase:
        horn(32 + beat, beats * 0.95, key, 92)
        horn(64 + beat, beats * 0.95, key, 96)
        choir(64 + beat, beats * 0.95, key + 12, 74)
    return p


def final():
    """The Snuffer. C minor, everything at once, then the flame's theme against it."""
    p = Piece(152, 32)
    roots = [36, 36, 32, 34, 36, 36, 39, 43] * 4
    chords = {36: [48, 51, 55], 32: [44, 48, 51], 34: [46, 50, 53], 39: [51, 55, 58], 43: [47, 50, 55]}
    battle(p, roots, chords, [0, 12, 7, 0, 12, 7, 8, 7])
    horn, choir, tremolo, taiko, bells = (p.part(x) for x in (HORN, CHOIR, TREMOLO, TAIKO, BELLS))
    for bar, root in enumerate(roots):
        at = bar * 4
        for k in chords[root]:
            choir(at, 3.9, k + 12, 58 if bar < 16 else 72)
        for beat in (0, 0.75, 1.5, 2.5, 3):
            taiko(at + beat, 0.4, 40, 74)
        if bar % 8 == 0:
            bells(at, 4, root + 24, 90)
        if bar % 8 >= 6:
            tremolo(at, 4, root + 36, 60 + (bar % 8 - 6) * 20)
    for start, lift in [(32, 0), (64, 0), (96, 12)]:
        for beat, beats, key in [(0, 1.5, 67), (1.5, .5, 70), (2, 2, 74), (4, 1, 72), (5, 3, 74),
                                 (8, 3, 75), (11, 1, 74), (12, 4, 70), (16, 1.5, 67), (17.5, .5, 70),
                                 (18, 2, 75), (20, 4, 79), (24, 2, 77), (26, 2, 75), (28, 4, 74)]:
            horn(start + beat, beats * 0.95, key, 100)
            if lift:
                tremolo(start + beat, beats * 0.95, key + lift, 72)
    return p


MUSIC = {"moss": (moss, -21), "crystal": (crystal, -22), "forge": (forge, -20), "heart": (heart, -21),
         "boss": (boss, -16), "final": (final, -15.5)}


# --- Writing -------------------------------------------------------------------

# An effect stays uncompressed if ADPCM's error comes closer than this to it.
MIN_SNR_DB = 18.0


def write_pcm(path, data, rate, channels):
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = np.clip(np.round(data * 32767), -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())


def ffmpeg(*args):
    return subprocess.run(["ffmpeg", "-loglevel", "error", "-y", *map(str, args)],
                          check=True, stdout=subprocess.PIPE).stdout


# Keeps encoder versions and random stream ids out of the files.
BITEXACT = ["-map_metadata", "-1", "-fflags", "+bitexact", "-flags:a", "+bitexact"]


def write_effect(path, data, rate):
    """Mono or (frames, 2) float to IMA ADPCM, a quarter of the size of PCM.

    Hissy high-pitched sounds suit it badly; those are left as 16-bit PCM."""
    channels = 1 if data.ndim == 1 else data.shape[1]
    write_pcm(path, data, rate, channels)
    with tempfile.TemporaryDirectory() as tmp:
        small = Path(tmp) / "a.wav"
        ffmpeg("-i", path, "-c:a", "adpcm_ima_wav", "-trellis", "5", "-block_size", "256", *BITEXACT, small)
        a, b = (np.frombuffer(ffmpeg("-i", f, "-f", "s16le", "-"), dtype="<i2").astype(np.float64)
                for f in (path, small))
        noise_power = np.sum((a - b[:len(a)]) ** 2)
        if np.sum(a ** 2) >= noise_power * 10 ** (MIN_SNR_DB / 10):
            path.write_bytes(small.read_bytes())


def write_music(path, data, rate):
    """(frames, 2) float to Ogg Vorbis."""
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "a.wav"
        write_pcm(raw, data, rate, 2)
        ffmpeg("-i", raw, "-c:a", "libvorbis", "-q:a", "2", *BITEXACT, path)


def bake_sound(name):
    builder, peak = SOUNDS[name]
    x = highpass(builder(), 30)
    loud = np.nonzero(np.abs(x) > np.max(np.abs(x)) * 0.003)[0]
    x = x[:loud[-1] + 1]
    fade_in, fade_out = samples(0.002), min(samples(0.02), len(x))
    x[:fade_in] *= np.linspace(0, 1, fade_in)
    x[-fade_out:] *= np.linspace(1, 0, fade_out)
    x = resample_poly(x, 1, SR // OUT_SR)
    x *= 10 ** (peak / 20) / np.max(np.abs(x))
    write_effect(ASSETS / f"sfx/ember/{name}.wav", x, OUT_SR)


def bake_music(name):
    build, level = MUSIC[name]
    piece = build()
    beats = piece.bars * 4
    twice = piece.notes + [(b + beats, d, k, v, c) for b, d, k, v, c in piece.notes]
    audio = render_midi(twice, piece.programs, piece.bpm, beats * 2 + 8, gain=0.4, room=0.8)
    loop = int(round(beats * round(60_000_000 / piece.bpm) / 1e6 * SR))
    body = audio[loop:loop * 2].copy()
    blend = samples(0.03)  # hides the renderer's timing jitter at the seam
    w = np.linspace(0, 1, blend)[:, None]
    body[-blend:] = body[-blend:] * (1 - w) + audio[loop - blend:loop] * w
    body = resample_poly(body, 1, SR // OUT_SR, axis=0)
    body *= 10 ** (level / 20) / np.sqrt(np.mean(body ** 2))
    body = np.tanh(body / 0.9) * 0.9  # rounds off the odd peak
    write_music(ASSETS / f"music/{name}.ogg", body, OUT_SR)


def main():
    listed = (ROOT / "app/src/main/cpp/audio/sound_list.h").read_text()
    wanted = set(re.findall(r'"sfx/ember/(\w+)\.wav"', listed))
    tracks = set(re.findall(r'"music/(\w+)\.ogg"', listed))
    if set(SOUNDS) & set(MUSIC):
        sys.exit(f"effects and tracks share names: {set(SOUNDS) & set(MUSIC)}")
    if wanted != set(SOUNDS) or tracks != set(MUSIC):
        sys.exit(f"sound_list.h and this script differ: {sorted(wanted ^ set(SOUNDS))} {sorted(tracks ^ set(MUSIC))}")
    names = sys.argv[1:] or [*SOUNDS, *MUSIC]
    for name in names:
        global rng
        rng = np.random.default_rng(zlib.crc32(name.encode()))  # each sound stands alone
        (bake_music if name in MUSIC else bake_sound)(name)
    print(f"baked {len(set(names))} files")


if __name__ == "__main__":
    main()
