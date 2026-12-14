"""Smoke-test Yota VST3 bundles and render the dry loop, six effects and a preview."""
# Python 3.12: python -m pip install numpy pedalboard==0.9.26

import argparse
import wave
from pathlib import Path

import numpy as np
from pedalboard import load_plugin

import demo_loop


RATE = demo_loop.RATE
PLUGINS = ("YotaAero", "YotaDream", "YotaWeird", "YotaSynth", "YotaBreaks", "YotaVapor")


def rms(audio):
    return np.sqrt(np.mean(np.square(audio, dtype=np.float64)))


def run_plugin(bundle, dry):
    # Pedalboard on Windows scans the actual module, not the bundle directory.
    module = bundle / "Contents" / "x86_64-win" / bundle.name if bundle.is_dir() else bundle
    plugin = load_plugin(str(module.resolve()))
    params = plugin.parameters
    # Hosts may expose additional controls and append units to the Python names.
    mix = next((p for key, p in params.items() if key.split("_")[0] == "mix"), None)
    if mix is None:
        raise RuntimeError(f"{bundle.name}: missing Mix in {list(params)}")

    def process(reset):
        audio = plugin.process(dry.copy(), RATE, buffer_size=512, reset=reset)
        if audio.shape != dry.shape or not np.isfinite(audio).all():
            raise RuntimeError(f"{bundle.name}: invalid output, shape {audio.shape}")
        return audio

    wet = process(reset=True)
    change = rms(wet - dry) / rms(dry)
    if change < .01 or rms(wet) < .01 * rms(dry):
        raise RuntimeError(f"{bundle.name}: unchanged or silent at default settings")

    # Keep the effect's history alive to exercise the smoothed transition to dry.
    # Output stays at its factory setting of 0 dB.
    mix.raw_value = 0.0
    check = process(reset=False)
    error = np.max(np.abs(check[RATE // 2:] - dry[RATE // 2:]))
    if error > 1e-4:
        raise RuntimeError(f"{bundle.name}: Mix=0 error {error:.6g}")
    print(f"{bundle.stem}: change {change:.1%} RMS, dry error {error:.2g}")
    return wet


def weighted_level(clip):
    """Stereo K-weighted RMS, ungated over the same two bars of music."""
    # BS.1770 shelf and high-pass sections at 48 kHz. Padding lets the filters decay.
    if RATE != 48_000:
        raise ValueError("K-weighting coefficients require 48 kHz")
    n = len(clip) + RATE // 4
    spectrum = np.fft.rfft(clip.astype(np.float64), n=n, axis=0)
    for b, a in (
        ([1.53512485958697, -2.69169618940638, 1.19839281085285],
         [1, -1.69065929318241, .73248077421585]),
        ([1, -2, 1], [1, -1.99004745483398, .99007225036621]),
    ):
        response = np.fft.rfft(b, n=n) / np.fft.rfft(a, n=n)
        spectrum *= response[:, None]
    filtered = np.fft.irfft(spectrum, n=n, axis=0)[:len(clip)]
    return rms(filtered)


def preview(tracks):
    # Bars 3 and 4 leave two bars of real input to prime delays and slice buffers.
    bar = 16 * demo_loop.STEP
    fade = np.sin(np.linspace(0, np.pi / 2, RATE // 100))[:, None] ** 2
    clips = []
    for audio in tracks:
        clip = audio[2 * bar:4 * bar].astype(np.float64)
        clip[:len(fade)] *= fade
        clip[-len(fade):] *= fade[::-1]
        level = weighted_level(clip)
        if level < 1e-7:
            raise RuntimeError("Silent preview segment")
        clips.append(clip / level)
    joined = np.concatenate(clips)
    return joined * (.89 / np.max(np.abs(joined)))


def write_wav(path, audio):
    with wave.open(str(path), "wb") as out:
        out.setparams((2, 2, RATE, len(audio), "NONE", "not compressed"))
        out.writeframes(np.rint(audio * 32767).astype("<i2").tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plugins", type=Path, help="Directory containing the .vst3 bundles")
    parser.add_argument("output", type=Path, help="Directory for the eight WAV files")
    args = parser.parse_args()
    dry = demo_loop.render().astype(np.float32)
    tracks = {"dry": dry}
    for name in PLUGINS:
        tracks[name] = run_plugin(args.plugins / f"{name}.vst3", dry)

    # Preserve relative gain across the full-length files. Only the preview is matched.
    gain = min(1.0, .98 / max(np.max(np.abs(audio)) for audio in tracks.values()))
    comparison = preview(tracks.values())
    args.output.mkdir(parents=True, exist_ok=True)
    for name, audio in tracks.items():
        write_wav(args.output / f"{name}.wav", gain * audio)
    write_wav(args.output / "preview.wav", comparison)


if __name__ == "__main__":
    main()
