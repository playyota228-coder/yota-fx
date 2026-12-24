"""Checks of the built Yota Haze VST3 through pedalboard (a real VST3 host).

Run: .venv\\Scripts\\python.exe -I tests\\test_plugin.py [path to YotaHaze.vst3]
Exit code 0 when every check passes.
"""
import sys
import time
from pathlib import Path

import numpy as np
import pedalboard

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from analyze import load  # noqa: E402

FAILS = []


def check(name, ok, info=""):
    print(f"  [{'ok' if ok else 'FAIL'}] {name} {info}")
    if not ok:
        FAILS.append(name)


def db(x):
    return 20.0 * np.log10(max(float(x), 1e-12))


def module_path(p):
    p = Path(p)
    if p.is_dir():
        p = p / "Contents" / "x86_64-win" / p.name
    return p


def param(plugin, prefix):
    for name in plugin.parameters:
        if name == prefix or name.startswith(prefix + "_"):
            return name
    raise KeyError(f"{prefix!r} not in {list(plugin.parameters)}")


def set_all(plugin, values):
    for k, v in values.items():
        setattr(plugin, param(plugin, k), v)


def best_lag(x, y, max_lag=2000):
    """Lag of y against x (samples) by cross-correlation of the first channel."""
    n = min(len(x), len(y), 1 << 16)
    a, b = x[:n], y[:n]
    f = np.fft.irfft(np.fft.rfft(b, 2 * n) * np.conj(np.fft.rfft(a, 2 * n)))
    f = np.concatenate([f[-max_lag:], f[:max_lag + 1]])
    return int(np.argmax(f)) - max_lag


DEFAULTS = dict(haze=40, space=35, dust=15, echo=0, mix=100, output=0, wow=50, flutter=35, drive=40, tone=60,
                low_cut=40, crush=0, size=55, decay=3.5, pre_delay=25, shimmer=0, duck=35, feedback=40, width=110)


def main():
    path = module_path(sys.argv[1] if len(sys.argv) > 1 else ROOT / "build/plugin/bin/YotaHaze.vst3")
    print(f"module: {path}")
    plugin = pedalboard.load_plugin(str(path))
    names = list(plugin.parameters)
    print(f"plugin: {plugin.name!r}, {len(names)} parameters: {', '.join(names)}")
    check("name", plugin.name == "Yota Haze", plugin.name)
    for k in list(DEFAULTS) + ["echo_time", "auto_gain", "bypass"]:
        try:
            param(plugin, k)
        except KeyError as e:
            check(f"parameter {k}", False, str(e))

    rng = np.random.default_rng(7)

    # 1. Rates and buffer sizes: finite, no overs.
    for sr in (44100, 48000, 96000):
        t = np.arange(3 * sr) / sr
        x = (0.3 * np.sin(2 * np.pi * 220 * t) + 0.1 * rng.standard_normal(t.size)).astype(np.float32)
        x = np.stack([x, np.roll(x, 37)])
        for bs in (64, 333, 4096):
            plugin.reset()
            y = plugin(x, sr, buffer_size=bs)
            ok = bool(np.all(np.isfinite(y))) and float(np.max(np.abs(y))) <= 1.0
            check(f"{sr} Hz buffer {bs}", ok, f"peak {db(np.max(np.abs(y))):+.2f} dBFS")

    # 2. Same sound as the engine tools: default settings on the demo loop vs render.exe output.
    dry_path, ref_path = ROOT / "out/demo_dry.wav", ROOT / "out/demo_p0.wav"
    if dry_path.exists() and ref_path.exists():
        dry, sr = load(str(dry_path))
        ref, _ = load(str(ref_path))
        dry, ref = np.ascontiguousarray(dry.T), np.ascontiguousarray(ref.T)   # load gives (frames, channels)
        set_all(plugin, DEFAULTS)
        setattr(plugin, param(plugin, "bypass"), False)
        plugin.reset()
        y = plugin(dry.astype(np.float32), sr, buffer_size=512)
        lag = best_lag(ref[0], y[0])
        n = min(ref.shape[1], y.shape[1] - max(lag, 0)) - 1000
        a = ref[:, 1000:n]
        b = y[:, 1000 + lag:n + lag] if lag >= 0 else y[:, 1000:n]
        err = db(np.sqrt(np.mean((a - b) ** 2)) / (np.sqrt(np.mean(a ** 2)) + 1e-12))
        check("matches render.exe First Light", err < -40, f"lag {lag}, difference {err:.1f} dB")
    else:
        print("  (skip render match: out/demo_dry.wav or out/demo_p0.wav missing)")

    # 3. Bypass gives the dry signal (only delayed by the reported latency).
    x = (0.25 * rng.standard_normal((2, 48000))).astype(np.float32)
    setattr(plugin, param(plugin, "bypass"), True)
    plugin.reset()
    y = plugin(x, 48000, buffer_size=512)
    lag = best_lag(x[0], y[0])
    a = x[:, 2000:40000]
    b = y[:, 2000 + lag:40000 + lag]
    check("bypass is dry", float(np.max(np.abs(a - b))) < 1e-6, f"lag {lag}, max error {np.max(np.abs(a - b)):.2e}")
    setattr(plugin, param(plugin, "bypass"), False)

    # 4. Everything at the top: still finite and decaying.
    for k in DEFAULTS:
        if k == "output":   # +12 dB of output gain is applied after the clipper on purpose
            continue
        p = plugin.parameters[param(plugin, k)]
        setattr(plugin, param(plugin, k), p.range[1] if p.range[1] is not None else 100)
    x = np.zeros((2, 48000 * 12), np.float32)
    # Input stays below 0 dBFS: the 20 ms bypass crossfade after the previous check passes the dry signal as is.
    x[:, :48000 * 2] = np.clip(0.4 * rng.standard_normal((2, 48000 * 2)), -0.99, 0.99).astype(np.float32)
    plugin.reset()
    y = plugin(x, 48000, buffer_size=512)
    tail = db(np.sqrt(np.mean(y[:, -48000:] ** 2)))
    early = db(np.sqrt(np.mean(y[:, 48000 * 3:48000 * 4] ** 2)))
    check("max settings finite", bool(np.all(np.isfinite(y))) and float(np.max(np.abs(y))) <= 1.0,
          f"peak {db(np.max(np.abs(y))):+.2f}")
    check("max settings tail decays", tail < early - 6, f"{early:.1f} -> {tail:.1f} dB")

    # 5. Load: seconds of processing per second of audio at 48 kHz, defaults.
    set_all(plugin, DEFAULTS)
    x = (0.2 * rng.standard_normal((2, 48000 * 10))).astype(np.float32)
    plugin.reset()
    t0 = time.perf_counter()
    plugin(x, 48000, buffer_size=512)
    cpu = (time.perf_counter() - t0) / 10.0 * 100.0
    print(f"  load: {cpu:.1f} % of one core at 48 kHz (defaults)")

    print("RESULT:", "OK" if not FAILS else f"FAILED: {', '.join(FAILS)}")
    return 0 if not FAILS else 1


if __name__ == "__main__":
    sys.exit(main())
