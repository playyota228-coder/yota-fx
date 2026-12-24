# Yota Haze 1.0

[Русский](README.md) · **English**

One VST3 effect for the FL Studio master channel on Windows x64. It makes the whole track sound like an old cassette and sends it into a big space: tape wow and flutter, warm saturation, vinyl dust, a large reverb with shimmer and a tape echo in project tempo.

**[Download Yota Haze for Windows](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/downloads/Yota-Haze-Windows-x64.zip)** · [Listen to before and after, MP3, 82 seconds](https://github.com/playyota228-coder/yota-fx/raw/refs/heads/main/docs/before-after.mp3)

![Yota Haze panel](docs/panel.png)

In the before and after file every preset plays 4.4 seconds dry, then the same passage processed. Order: First Light, Worn Cassette, Midnight Radio, Slowed Dream, Cathedral Haze, Dusty Vinyl, Tape Echo, Broken Sampler, Clean Air. The source is a synthesized 82 BPM loop from `tools/demo_loop.py`.

### Install in FL Studio

1. Unpack the archive. Copy the **Yota FX** folder to `C:\Program Files\Common Files\VST3\`. Windows asks for administrator rights. If an older Yota FX folder is already there, just add `YotaHaze.vst3` to it.
2. In FL Studio open **Options → Manage plugins** and press **Find more plugins**.
3. Open the mixer with **F9**, select the **Master** track, a free slot, then **More plugins** and type **Yota Haze**.

The effect delays the sound by 6 ms; FL Studio compensates for that automatically. The echo follows the project tempo; without tempo information it uses 120 BPM.

### Controls

- **Pad**: drag the dot. To the right means more **Haze** (tape, saturation, lost highs), up means more **Space** (reverb and room). Double-click returns it to the start.
- **Dust** adds vinyl crackle, pops and hiss. It goes quiet by itself in silence, so the end of the track stays clean.
- **Echo** is a ping-pong tape echo. **Mix** blends the processing with the original. **Output** is the output level.
- Turn knobs by moving the mouse up and down. Hold **Shift** for fine steps; the wheel works too; double-click resets a knob.
- **TWEAK** opens the detail page. **Tape**: Wow, Flutter, Drive, Tone, Low Cut, Crush. **Space**: Size, Decay, Pre-delay, Shimmer (an octave-up glow), Duck (the reverb steps back on hits), Width. **Echo**: note length and Feedback. Haze and Space set *how much*, the detail page sets the *character*.
- **AUTO GAIN** keeps the loudness close to the original for a fair comparison.
- The power button bypasses the effect with a 20 ms crossfade.
- Switch presets with the arrows or pick one from the list by clicking the name. A dot next to the name means the preset was edited.

![Detail page](docs/tweak.png)

### Build and test

Tested with [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) (clang), CMake 3.20+ and Ninja. On first configure CMake fetches [DPF](https://github.com/DISTRHO/DPF) at a pinned commit; a local copy in `deps/DPF` with the pugl submodule is used if present.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build
# engine: all sample rates, buffer sizes, bypass, tails
clang++ -std=c++17 -O2 -ffast-math -fno-finite-math-only -static -Isrc tests/check.cpp -o build/check.exe
./build/check.exe
# the built VST3 in a real host
python -m pip install numpy pedalboard==0.9.26 pillow av
python tests/test_plugin.py build/bin/YotaHaze.vst3
```

`tools/render.cpp` runs a WAV through the engine without a host; `tools/snap_ui.py` takes a picture of the plugin window. The panel mockup is `mock/index.html`.

The sound engine in `src/dsp` does not depend on DPF. Tape is a modulated delay with cubic interpolation, saturation is tanh with antiderivative antialiasing (ADAA), the reverb is an 8-line FDN with diffusers, and shimmer shifts the tail an octave up. The panel is drawn with NanoVG; the sunset on the pad is a GLSL shader.

The previous version, Yota FX 0.2.0 with six separate effects, stays in the repository history under the tag `v0.2.0`.

Third-party components are listed in [THIRD_PARTY.txt](THIRD_PARTY.txt).
