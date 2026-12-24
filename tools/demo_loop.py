"""Clean demo loop for listening tests: 82 BPM, Rhodes-like chords, bass, drums, a small melody.
Everything is synthesized here, so there are no rights issues. Usage: python demo_loop.py out.wav [bars]"""
import sys, wave
import numpy as np

SR = 48000
BPM = 82.0
BEAT = 60.0 / BPM
rng = np.random.default_rng(7)


def note_hz(n):  # MIDI note number
    return 440.0 * 2 ** ((n - 69) / 12)


def fft_filter(x, lo=None, hi=None):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    g = np.ones_like(f)
    if lo: g *= 1 / np.sqrt(1 + (lo / np.maximum(f, 1)) ** 4)
    if hi: g *= 1 / np.sqrt(1 + (f / hi) ** 4)
    return np.fft.irfft(X * g, len(x))


def ep(freq, dur, vel):
    t = np.arange(int(dur * SR)) / SR
    env = np.exp(-t / 1.6) * np.minimum(1, t / 0.004)
    tine = np.exp(-t / 0.06) * 0.12 * np.sin(2 * np.pi * freq * 7.1 * t)
    body = np.sin(2 * np.pi * freq * t + 0.6 * np.exp(-t / 0.4) * np.sin(2 * np.pi * freq * t))
    body += 0.18 * np.sin(2 * np.pi * freq * 2 * t) * np.exp(-t / 0.7)
    trem = 1 + 0.12 * np.sin(2 * np.pi * 4.2 * t)
    return vel * (body * env * trem + tine)


def bass(freq, dur):
    t = np.arange(int(dur * SR)) / SR
    env = np.minimum(1, t / 0.008) * np.exp(-t / 0.9)
    return (np.sin(2 * np.pi * freq * t) + 0.25 * np.sin(4 * np.pi * freq * t)) * env


def kick():
    t = np.arange(int(0.5 * SR)) / SR
    f = 46 + 90 * np.exp(-t / 0.035)
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph) * np.exp(-t / 0.22) + 0.3 * np.exp(-t / 0.003) * rng.standard_normal(len(t)) * 0.3


def snare():
    t = np.arange(int(0.35 * SR)) / SR
    n = fft_filter(rng.standard_normal(len(t)), lo=1200, hi=9000) * np.exp(-t / 0.09)
    tone = np.sin(2 * np.pi * 185 * t) * np.exp(-t / 0.05)
    return 0.55 * n / np.abs(n).max() + 0.45 * tone


def hat(open_=False):
    t = np.arange(int((0.25 if open_ else 0.08) * SR)) / SR
    n = fft_filter(rng.standard_normal(len(t)), lo=7000, hi=16000)
    return n / np.abs(n).max() * np.exp(-t / (0.09 if open_ else 0.018))


def place(buf, s, t0, gain=1.0):
    i = int(t0 * SR)
    j = min(len(buf), i + len(s))
    if i < len(buf):
        buf[i:j] += s[: j - i] * gain


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "demo_dry.wav"
    bars = int(sys.argv[2]) if len(sys.argv) > 2 else 8
    total = bars * 4 * BEAT + 3.0
    n = int(total * SR)
    L, R = np.zeros(n), np.zeros(n)
    chords = [[53, 57, 60, 64], [52, 55, 59, 62], [50, 53, 57, 60], [48, 52, 55, 59]]  # Fmaj7 Em7 Dm7 Cmaj7
    roots = [41, 40, 38, 36]
    melody = [(0, 72, 1.0), (1.5, 69, 0.5), (2, 67, 1.0), (3, 64, 1.0), (4, 65, 1.5), (5.5, 67, 0.5), (6, 64, 2.0),
              (8, 72, 1.0), (9, 74, 0.5), (9.5, 72, 0.5), (10, 69, 2.0), (12, 67, 1.0), (13, 64, 1.0), (14, 62, 2.0)]
    K, S, H, HO = kick(), snare(), hat(), hat(True)
    for b in range(bars):
        t0 = b * 4 * BEAT
        c = chords[b % 4]
        for k, nn in enumerate(c):  # slightly strummed chord, spread in stereo
            s = ep(note_hz(nn), 4 * BEAT + 1.2, 0.17)
            pan = -0.35 + 0.7 * k / 3
            place(L, s, t0 + 0.012 * k, 1 - max(0, pan))
            place(R, s, t0 + 0.012 * k, 1 + min(0, pan))
        for k, nn in enumerate(c[1:]):  # off-beat stab
            s = ep(note_hz(nn + 12), 1.2, 0.06)
            place(L, s, t0 + 2.5 * BEAT, 0.9); place(R, s, t0 + 2.5 * BEAT, 1.0)
        bs = bass(note_hz(roots[b % 4]), 2.2 * BEAT)
        place(L, bs, t0, 0.5); place(R, bs, t0, 0.5)
        bs2 = bass(note_hz(roots[b % 4] + 7), 1.2 * BEAT)
        place(L, bs2, t0 + 2.75 * BEAT, 0.4); place(R, bs2, t0 + 2.75 * BEAT, 0.4)
        for beat in range(4):
            tb = t0 + beat * BEAT
            if beat in (0, 2) or (beat == 3 and b % 2):
                kt = tb + (0.5 * BEAT if beat == 3 else 0)
                place(L, K, kt, 0.8); place(R, K, kt, 0.8)
            if beat in (1, 3):
                place(L, S, tb + 0.01, 0.42); place(R, S, tb + 0.01, 0.48)
            for e in range(2):
                th = tb + e * BEAT * 0.56
                hs = HO if (e == 1 and beat == 3) else H
                g = 0.09 if e == 0 else 0.06
                place(L, hs, th, g * 1.1); place(R, hs, th, g * 0.8)
        if b % 4 == 0 and b >= 4:  # melody over the second half
            for (bt, nn, du) in melody:
                s = ep(note_hz(nn), du * BEAT + 0.8, 0.11)
                place(L, s, t0 + bt * BEAT, 0.8); place(R, s, t0 + bt * BEAT, 1.0)
    mix = np.stack([L, R], 1)
    mix /= np.abs(mix).max() / 10 ** (-1.0 / 20)
    pcm = (np.clip(mix, -1, 1) * 8388607).astype(np.int32)
    b = np.zeros((pcm.shape[0], 2, 3), np.uint8)
    for k in range(3):
        b[:, :, k] = (pcm >> (8 * k)) & 0xFF
    with wave.open(out, "wb") as w:
        w.setnchannels(2); w.setsampwidth(3); w.setframerate(SR)
        w.writeframes(b.tobytes())
    print(out, f"{total:.1f} s")


if __name__ == "__main__":
    main()
