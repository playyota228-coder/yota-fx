"""One listening file: for each preset, the same passage dry then processed.
python ab_tour.py dry.wav out.wav start_sec seg_sec wet0.wav wet1.wav ..."""
import sys, wave
import numpy as np
sys.path.insert(0, __file__.rsplit('\\', 1)[0])
from analyze import load


def save(path, x, sr):
    pcm = (np.clip(x, -1, 1) * 8388607).astype(np.int32)
    b = np.zeros((pcm.shape[0], 2, 3), np.uint8)
    for k in range(3):
        b[:, :, k] = (pcm >> (8 * k)) & 0xFF
    with wave.open(path, "wb") as w:
        w.setnchannels(2); w.setsampwidth(3); w.setframerate(sr); w.writeframes(b.tobytes())


dry, sr = load(sys.argv[1])
start, seg = float(sys.argv[3]), float(sys.argv[4])
i0, n = int(start * sr), int(seg * sr)
fade = np.ones(n)
f = int(0.03 * sr)
fade[:f] = np.linspace(0, 1, f); fade[-f:] = np.linspace(1, 0, f)
parts = []
for p in sys.argv[5:]:
    wet, _ = load(p)
    parts += [dry[i0:i0 + n] * fade[:, None], wet[i0:i0 + n] * fade[:, None], np.zeros((int(0.35 * sr), 2))]
save(sys.argv[2], np.concatenate(parts), sr)
print(sys.argv[2], f"{sum(len(x) for x in parts) / sr:.0f} s")
