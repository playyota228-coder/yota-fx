# Yota FX 0.2.0

[Русский](README.md) · **English**

Six stereo VST3 effects for FL Studio on Windows x64. Turn a piano chord into a trail of glassy echoes, give a melody a slow tape wobble, or chop a drum loop into a new rhythm. Each effect includes eight presets, three control pages and an optional layer of recorded sounds.

**[Download Yota FX for Windows x64](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/downloads/Yota-FX-Windows-x64.zip)** · [Hear the six effects (WAV, 28 s)](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/docs/preview.wav) · [Explore the controls](docs/CONTROLS.en.md)

## Pick an effect

The demo starts with four seconds of the dry loop. Each effect then plays the same four seconds at matched loudness.

| | |
|---|---|
| ![Frutiger Aero with the Blue Lagoon preset](docs/panels/aero.png) | ![Dreamcore with the Half Awake preset](docs/panels/dream.png) |
| **0:04 · Frutiger Aero** layers an octave above your notes and sends bright echoes across the stereo field. Try **Blue Lagoon** on keys. | **0:08 · Dreamcore** lets chords drift into a soft, spacious reverb tail. Try **Endless Hall** on a sparse piano part. |
| ![Weirdcore with the False Memory preset](docs/panels/weird.png) | ![Synthwave with the Night Drive preset](docs/panels/synth.png) |
| **0:12 · Weirdcore** blends reversed fragments with a pitch-shifted double. Start with **False Memory** for a voice an octave below the melody. | **0:16 · Synthwave** pairs a tempo-synced pulse with two chorus voices and warm echoes. Try **Neon Arp** on a repeating synth line. |
| ![Breakcore with the Cut Up preset](docs/panels/breaks.png) | ![Vaporwave with the Poolside preset](docs/panels/vapor.png) |
| **0:20 · Breakcore** rearranges, repeats and reverses slices of your beat. Try **Cut Up** on drums and let it run for four bars in 4/4 to hear the pattern change. | **0:24 · Vaporwave** gives sustained notes a gentle tape wobble. **Poolside** drops an electric piano by five semitones and rolls off the highs while keeping the project tempo. |

[Compare 0.1.0 and 0.2.0 (WAV, 48 s)](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/docs/compare.wav). Each pair plays the old version for four seconds, then the new version for four seconds, in the order above.

## Install in FL Studio

1. Close FL Studio and unzip the download. Copy the **Yota FX** folder containing six `.vst3` files into `C:\Program Files\Common Files\VST3\`. Windows may ask for administrator permission. When updating, replace the older files and keep one copy of each effect.
2. In FL Studio, open **Options → Manage plugins**, enable **Verify plugins** and select **Find more plugins**. See [Image-Line’s installation guide](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_externalplugins.htm).
3. Press **F9** to open the Mixer. Pick a track that already has audio playing, select an empty effect slot, open **More plugins** and search for **Yota**. Start with one effect at a time.

FL Studio recalls the settings stored in existing projects. To try the new defaults, select the first preset by name. Keep a copy of the original project if you plan to compare versions.

## Dial in the sound

- **Main** gives you three controls specific to the effect, plus **Texture**, **Mix** and **Output**. Drag a knob vertically, hold **Shift** for fine adjustments or right-click to restore that knob’s value from the first factory preset.
- **[Shape](docs/panels/shape.png)** adjusts the low and high cuts and stereo width of the processed signal. Use **Duck** to let attacks through and **Release** to control how quickly the effect returns.
- **[Detail](docs/panels/detail.png)** opens six controls unique to each effect, such as the slice grid and pattern in Breakcore or the predelay and decay in Dreamcore. Tempo-based controls fall back to 120 BPM when the host provides no tempo.
- **Texture** mixes in recorded bubbles, wind chimes, a reversed telephone bell, a TR-808 clap, snare and hi-hat hits, or vinyl crackle. All 48 presets start at zero. Try 15–30% to hear the layer follow your input. It is included in exports.
- **Clicks** plays a short mechanical click through the Windows audio device when you use a control. It starts off, operates independently of Texture and stays out of FL Studio exports. Exclusive audio device access can prevent playback.
- **Presets and A/B** let you compare settings. Click the preset name to open the list or use the arrows to step through it. Switching to B for the first time copies A. The alternate settings last until you close the editor. The project stores the active settings.
- **Active / Bypass** switches between processed and dry audio. Match levels with Output before comparing. With Mix at 0% and Output at 0 dB, you hear the original signal.

## Build and test

Use Git, CMake 3.22 or newer, Visual Studio 2022 with the Desktop development with C++ workload, and the Windows SDK. CMake fetches a pinned revision of [DPF](https://github.com/DISTRHO/DPF). For an offline build, pass `-DFETCHCONTENT_SOURCE_DIR_DPF=...` and point it to a local checkout including the Pugl submodule.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python -m pip install numpy pedalboard==0.9.26
python tools/render.py build/bin out/audio
./build/Release/panel-preview.exe assets out/panels
```

The VST3 bundles appear in `build/bin`. The download contains the modules from `Contents/x86_64-win` with their artwork and audio embedded.

The tests cover all presets, parameter response, reset, bypass, in-place processing and pitch shifting. The engine runs at 44.1, 48 and 96 kHz in the test suite. [The renderer](tools/render.py) loads all six VST3 modules through Pedalboard and processes an [original demo loop](tools/demo_loop.py).

To measure redraw time for an unchanged window and a moving knob, build the optional benchmark.

```powershell
cmake --build build --config Release --target paint-bench
./build/Release/paint-bench.exe assets
```

## Credits

The [recordings and source credits](assets/sounds/README.md) cover all eight CC0 samples. The panel artwork was created with ImageGen for Yota FX. The original prompts are available for the [first](assets/prompts-a.txt) and [second](assets/prompts-b.txt) sets of panoramas and the [first](assets/knobs-a.txt) and [second](assets/knobs-b.txt) sets of knobs.

[Listening references (Russian)](docs/REFERENCES.md) · [Third-party notices](THIRD_PARTY.txt)

Yota FX is an independent project.
