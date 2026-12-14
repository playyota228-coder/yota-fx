# Yota FX · Detail controls

[English overview](../README.en.md) · [Русский](CONTROLS.md)

[Frutiger Aero](#frutiger-aero) · [Dreamcore](#dreamcore) · [Weirdcore](#weirdcore) · [Synthwave](#synthwave) · [Breakcore](#breakcore) · [Vaporwave](#vaporwave)

Loop two bars and choose one of the eight presets. Turn up the effect on **Main** before adjusting it on **Detail**. For example, changing `Division` in Synthwave only affects what you hear when `Echo` is above zero. Try setting `Mix` to 100% while you listen, then blend the dry signal back in and match the volume with `Output`.

In version 0.2, each preset has its own **Detail** settings. FL Studio automation uses a 0–100% scale for these knobs. The plugin shows the units in the tables below. Fractions represent note lengths. For each example, start with the first preset and change only the controls listed.

**Shape** affects the wet signal. Use `Low Cut` and `High Cut` to trim the lows and highs. `Stereo` sets the width from mono to 200%. Raise `Duck` to pull the effect back on loud attacks. `Release` sets how quickly it returns.

**Main** and **Shape** share the same `Texture` knob. It blends in a recording specific to the effect, from bubbles in Aero to vinyl crackle in Vaporwave. All 48 presets start with this layer off. Try 20% to hear it. See the [seven audio samples and their credits](../assets/sounds/README.md).

## Frutiger Aero

`Glass` adds a soft chorus and a voice an octave up. `Ripple` sends echoes between the channels. `Air` brightens the top end and adds a short reverb.

| Detail | Range | What it does |
|---|---|---|
| Rate | 0.04–0.80 Hz | Sets the speed of the chorus modulation. |
| Depth | 0.2–6 ms | Sets how far the chorus sweeps. Turn up Glass to hear the movement more clearly. |
| Delay L / Delay R | 12–234 ms / 16–336 ms | Sets the delay on each side. Stagger the times for a call and response. |
| Feedback | 0–86% | Feeds part of each echo into the next repeat. Ripple also affects the amount. |
| Phase | 0–72% | Offsets the right channel’s modulation by a fraction of a cycle. At 50%, the two sides sweep in opposite directions. |

**Glassy keys.** Set Glass to 65%, Ripple to 40%, Rate to 0.30 Hz, Phase to 50%, Delay L to 94 ms and Delay R to 188 ms. At 160 BPM the echoes land about a sixteenth note and an eighth note after the attack.

## Dreamcore

`Haze` softens the highs going into the reverb. `Drift` lets the pitch wander. `Bloom` brings the reverb tail forward.

| Detail | Range | What it does |
|---|---|---|
| Predelay | 2–40 ms | Delays the drifting voice. Increase it to separate the attack from the reverb. |
| Decay | 0.4–8 s | Sets the approximate time for the low end of the tail to fade by 60 dB. |
| Damping | 500–6500 Hz | Lower the cutoff for a darker tail. |
| Rate / Depth | 0.03–0.51 Hz / 0–16 ms | Set the speed and depth of Drift. Short Predelay settings limit the depth automatically. |
| Early | 0–46% | Sends part of the signal straight into the reverb, bypassing Predelay. |

**Distant vocals with clear consonants.** Try Bloom at 80%, Drift at 20%, Predelay at 35 ms, Decay at 5.5 s, Early at 10% and Duck at 35%. Listen for the tail filling the gaps between phrases.

## Weirdcore

`Bend` makes the pitch sway. `Ghost` blends a pitch-shifted voice with reversed fragments from the opposite channel. `Pixels` adds a stepped digital edge.

| Detail | Range | What it does |
|---|---|---|
| Grain Size | 14–104 ms | Sets the size of the fragments used to pitch-shift Ghost. Shorter settings give it a grainier sound. |
| Detune | −12 to +12 st | Shifts Ghost in semitones. At 0 st it plays in unison. At −12 st it plays an octave lower. |
| Ghost Lag | 8–98 ms | Sets the base delay of the shifted voice. The right side arrives 17 ms later. |
| Bend Rate / Bend Lag | 0.06–1.20 Hz / 20–28 ms | Set the speed of the pitch movement and the base delay of the bent voice. |
| Hold | 0–0.74 ms | Sets how long Pixels holds each sample. The effect is strongest at high Pixels settings. |

**A ghostly double.** Try Ghost at 75%, Bend at 15%, Pixels at 10%, Detune at −5 st, Ghost Lag at 85 ms and Mix at 40%. Play a short note and listen for a lower reply.

## Synthwave

`Drive` adds harmonic saturation. `Width` blends in two stereo chorus voices. `Echo` adds rhythmic repeats that bounce between the channels and makes the wet signal pulse on each quarter note.

| Detail | Range | What it does |
|---|---|---|
| Division | 1/16, 1/8, 3/16, 1/4, 3/8 | Sets the time between repeats in sync with the project tempo. Choose 3/16 for a dotted eighth note. |
| Feedback | 26–88% | Controls how long the repeats last. Echo also affects their decay. |
| Damping | 400–9400 Hz | Filters the highs in the repeats. Lower it if the echo competes with the lead. |
| LFO Rate / LFO Depth | 0.05–0.71 Hz / 0.25–7.75 ms | Set the modulation speed and depth of the chorus controlled by Width. |
| Input | −12 to +12 dB | Sets the level going into Drive. Positive values push it further into saturation. |

**Pulsing arpeggio.** Set Echo to 75%, Width to 45%, Division to 3/16, Feedback to 65% and Damping to 3200 Hz. Play short, even eighth notes so the echoes fall between them.

## Breakcore

`Chop` controls how often the plugin slices the audio. `Reverse` sets the share of slices that play backwards. Raise `Repeat` to double more hits. Above 73%, some steps split into four. The pattern varies over 16 quarter notes. Keep `Chop` below 85% to preserve the start of each quarter note. Let the loop play for at least a bar so the effect has material to repeat.

| Detail | Range | What it does |
|---|---|---|
| Grid | 1/8, 1/16, 1/32 | Sets the length of each step before Repeat subdivides it. |
| Pattern | 1–9 | Selects where the cuts and reversals land. |
| Swing | −40 to +40% | Positive values delay the second step in each pair. Negative values bring it forward. Grid and Swing changes take effect on the next quarter note. |
| Fade | 0.2–3 ms | Smooths slice edges. Increase it if you hear clicks at the cuts. |
| Lookback | 1–7 steps | Sets how far back the plugin can reach for a slice. |
| Pan | −100 to +100% | Alternates the pan from step to step. Change the sign to swap sides. At 0% the original panning stays intact. |

**Snare fill.** Set Chop to 85%, Reverse to 10%, Grid to 1/16, Lookback to 2 and Fade to 2 ms. Automate Repeat from 25% to 90% over the last quarter note of the bar, then bring it back down.

## Vaporwave

`Pitch` lowers the wet signal by up to an octave while keeping the project tempo. `Flutter` adds a slow pitch drift and a faster wobble. `Dust` rolls off the highs and adds saturation. Leave Mix at 100%, as in Poolside, to hear only the shifted pitch. Use Texture separately for vinyl crackle.

| Detail | Range | What it does |
|---|---|---|
| Grain Size | 24–160 ms | Sets the size of the fragments used for pitch shifting. Try shorter settings on drums and longer ones on sustained chords. |
| Fine Tune | −50 to +50 ct | Adjusts Pitch in cents. One semitone equals 100 cents. |
| Wow Rate / Wow Depth | 0.04–0.88 Hz / 0.2–7 ms | Set the speed and depth of the slow tape drift. |
| Flut Rate | 0.6–9.6 Hz | Sets the speed of the faster wobble. Raise Flutter to hear both types of movement. |
| Saturation | 0–174% | Sets how hard Dust drives the saturation. |

**Tape chords that stay in key.** Try Pitch at 0 st, Fine Tune at −6 ct, Flutter at 30%, Wow Rate at 0.25 Hz, Dust at 50% and Mix at 45%. The dry notes hold their pitch while the processed chords drift slightly.
