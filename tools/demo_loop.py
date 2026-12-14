"""Render an original 8-bar stereo loop at 120 BPM. Usage: python tools/demo_loop.py dry.wav"""

import argparse
import wave

import numpy as np


RATE = 48_000
STEP = RATE * 60 // (120 * 4)  # frames per sixteenth
FRAMES = 8 * 16 * STEP
TAU = 2 * np.pi


def hz(note):
    return 440 * 2 ** ((note - 69) / 12)


def timebase(seconds):
    return np.arange(round(seconds * RATE)) / RATE


def envelope(t, attack, release):
    return np.minimum(1, t / attack) * np.minimum(1, (len(t) / RATE - t) / release)


def noise(rng, t, low, high):
    """Band-limited noise with smooth spectral shoulders."""
    f = np.fft.rfftfreq(len(t), 1 / RATE)
    spectrum = np.fft.rfft(rng.standard_normal(len(t)))
    spectrum *= (1 - np.exp(-(f / low) ** 4)) * np.exp(-(f / high) ** 4)
    return np.fft.irfft(spectrum, n=len(t)) / np.sqrt((high - low) / (RATE / 2))


def keys(note, steps, detune=1):
    t = timebase(steps * STEP / RATE + .22)
    p = TAU * hz(note) * detune * t
    tine = np.sin(p + .75 * np.exp(-10 * t) * np.sin(2.01 * p))
    body = .62 * tine + .38 * np.sin(.997 * p) + .16 * np.sin(2 * p)
    return body * (.4 + .6 * np.exp(-2.8 * t)) * envelope(t, .009, .22)


def glass(note):
    t = timebase(.85)
    p = TAU * hz(note) * t
    carrier = np.sin(p + .57 * np.exp(-14 * t) * np.sin(2.005 * p))
    rim = .23 * np.sin(2.002 * p) + .19 * np.sin(3.98 * p) + .12 * np.sin(6.23 * p)
    return (carrier * np.exp(-4.9 * t) + rim * np.exp(-17 * t)) * envelope(t, .003, .07)


def bass(note, steps):
    t = timebase(steps * STEP / RATE)
    p = TAU * hz(note) * (t + .001 * (1 - np.exp(-110 * t)))
    body = np.sin(p) + .32 * np.sin(2 * p) + .12 * np.sin(3 * p)
    return body * (.72 + .28 * np.exp(-6 * t)) * envelope(t, .012, .037)


def kick(rng):
    t = timebase(.29)
    p = TAU * (51 * t + 3.1 * (1 - np.exp(-49 * t)) + .53 * (1 - np.exp(-650 * t)))
    body = np.sin(p) + .16 * np.sin(2 * p) * np.exp(-24 * t)
    click = .26 * noise(rng, t, 1450, 7400) * np.exp(-470 * t)
    return (body * np.exp(-14 * t) + click) * envelope(t, .00055, .04)


def snare(rng):
    t = timebase(.24)
    p = TAU * (188 * t + .99 * (1 - np.exp(-90 * t)))
    shell = (np.sin(p) + .48 * np.sin(1.73 * p)) * np.exp(-28 * t)
    snap = noise(rng, t, 950, 9700) * (.55 * np.exp(-23 * t) + .34 * np.exp(-170 * t))
    # Two quiet secondary impacts keep the backbeat broad without adding reverb.
    for offset in (.008, .016):
        snap += .34 * noise(rng, t, 740, 3200) * np.exp(-340 * np.abs(t - offset))
    return (.78 * shell + snap) * envelope(t, .0007, .05)


def hat(rng, opened):
    t = timebase(.24 if opened else .085)
    fizz = noise(rng, t, 5350, 15000)
    metal = np.sin(TAU * 7291 * t) + np.sin(TAU * 9319 * t)
    return (fizz + .2 * metal) * np.exp(-(19 if opened else 66) * t) * envelope(t, .001, .018)


def render():
    rng = np.random.default_rng(4861)
    mix = np.zeros((FRAMES, 2))

    def add(step, signal, gain, pan=0):
        # Fold the final note tails back onto bar one, also for pickups before beat one.
        start = round(step * STEP) % FRAMES
        stereo = signal[:, None] * gain * np.sqrt([1 - pan, 1 + pan])
        count = min(len(signal), FRAMES - start)
        mix[start:start + count] += stereo[:count]
        mix[:len(signal) - count] += stereo[count:]

    # Root, voiced chord and syncopated top line in F# minor.
    score = [
        (38, (54, 57, 61, 64), ((0, 73), (3, 69), (6, 76), (10, 73), (14, 69))),
        (40, (52, 56, 59, 66), ((2, 71), (5, 68), (8, 66), (12, 68))),
        (30, (52, 57, 61, 68), ((0, 69), (3, 73), (7, 76), (10, 80), (14, 76))),
        (37, (52, 56, 59, 64), ((1, 75), (4, 73), (10, 68), (13, 71))),
        (38, (54, 57, 61, 64), ((0, 73), (3, 69), (6, 76), (10, 73), (12, 76), (14, 78))),
        (37, (52, 56, 59, 64), ((2, 76), (5, 75), (8, 73), (12, 68))),
        (35, (54, 57, 61, 62), ((0, 69), (3, 73), (7, 74), (10, 78), (14, 73))),
        (40, (52, 56, 61, 66), ((1, 71), (4, 68), (8, 66), (11, 68), (14, 69))),
    ]
    for bar, (root, chord, melody) in enumerate(score):
        pos = 16 * bar
        for i, note in enumerate(chord):
            pan = (-.54, .7, -.73, .57)[i]
            for onset, duration, gain in ((.045 * i, 8.6, .072), (10 + .032 * i, 3.5, .057)):
                add(pos + onset, keys(note, duration), gain, pan)
                add(pos + onset + .11, keys(note, duration, 1.004), .55 * gain, -pan)
        for j, (step, note) in enumerate(melody):
            add(pos + step + .03 * (step % 2), glass(note),
                .139 if step % 2 == 0 else .104, .14 * np.sin(j * 2 + bar))
        add(pos + .15, bass(root, 5.65), .169)
        add(pos + 6, bass(root + 12, 1.7), .094)
        add(pos + 8.1, bass(root, 4.6), .15)
        add(pos + 14, bass(root + 7, 1.73), .111)

        kicks = ((0, 6, 10), (0, 3, 9, 14), (0, 7, 10), (0, 6, 9))[bar % 4]
        for step in kicks:
            add(pos + step, kick(rng), .47 if step == 0 else .392)
        for step in (4, 12):
            add(pos + step + .032, snare(rng), .212)
        ghosts = (7, 11, 14, 15) if bar % 4 == 3 else (3, 10) if bar % 2 else (7, 15)
        for step in ghosts:
            add(pos + step + .07, snare(rng), .049 if step != 14 else .101, -.18)
        for step in range(0, 16, 2):
            opened = (step == 14 and bar % 2 == 0) or (step == 6 and bar % 2 == 1)
            add(pos + step + rng.uniform(0, .026), hat(rng, opened),
                .049 if step % 4 else .036, .27)
        for step in (1, 5, 9, 11, 15):
            add(pos + step + .07, hat(rng, False), .021, -.38)

    mix -= mix.mean(axis=0)
    return mix * (10 ** (-3 / 20) / np.max(np.abs(mix)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", help="Output WAV file")
    args = parser.parse_args()
    pcm = np.rint(render() * 32767).astype("<i2")
    with wave.open(args.output, "wb") as output:
        output.setparams((2, 2, RATE, FRAMES, "NONE", "not compressed"))
        output.writeframes(pcm.tobytes())
