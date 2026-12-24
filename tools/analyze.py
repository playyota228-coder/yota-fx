"""Compare rendered WAVs against the dry demo: null depth, brightness, tail, stereo width.
python analyze.py dry.wav wet1.wav [wet2.wav ...]"""
import sys, wave
import numpy as np


def load(p):
    with wave.open(p) as w:
        n, ch, sw, sr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
        b = np.frombuffer(w.readframes(n), np.uint8)
    if sw == 3:
        b = b.reshape(-1, 3).astype(np.int32)
        x = (b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16))
        x = np.where(x >= 1 << 23, x - (1 << 24), x) / 8388608.0
    else:
        x = np.frombuffer(b.tobytes(), np.int16) / 32768.0
    return x.reshape(-1, ch)[:, :2], sr


def db(x):
    return 20 * np.log10(max(float(x), 1e-12))


def rms(x):
    return np.sqrt(np.mean(x ** 2) + 1e-30)


def band(x, sr, lo, hi):
    X = np.abs(np.fft.rfft(x.mean(1))) ** 2
    f = np.fft.rfftfreq(len(x), 1 / sr)
    return X[(f >= lo) & (f < hi)].sum() / X.sum()


def main():
    dry, sr = load(sys.argv[1])
    n = len(dry)
    active = int(n - 3.0 * sr)  # the demo has 3 s of silence-ish tail at the end
    print(f"{'file':<16}{'null':>7}{'>4k':>7}{'<150':>7}{'tail1s':>8}{'tail3s':>8}{'corr':>6}{'side':>7}")
    for p in sys.argv[2:]:
        w, _ = load(p)
        a = w[:n]
        null = db(rms(a - dry) / rms(dry))
        hi = db(band(a[:active], sr, 4000, 20000) / band(dry[:active], sr, 4000, 20000))
        lo = db(band(a[:active], sr, 20, 150) / band(dry[:active], sr, 20, 150))
        t1 = db(rms(w[n:n + sr]))
        t3 = db(rms(w[n + 2 * sr:n + 3 * sr])) if len(w) > n + 3 * sr else float('nan')
        corr = np.corrcoef(a[:active, 0], a[:active, 1])[0, 1]
        side = db(rms(a[:active, 0] - a[:active, 1]) / rms(dry[:active, 0] - dry[:active, 1]))
        print(f"{p.split(chr(92))[-1][:15]:<16}{null:7.1f}{hi:7.1f}{lo:7.1f}{t1:8.1f}{t3:8.1f}{corr:6.2f}{side:7.1f}")


if __name__ == "__main__":
    main()
