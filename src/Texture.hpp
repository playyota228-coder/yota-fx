#pragma once
#include "Samples.hpp"

namespace yota {

// Playback only. Randomness changes timing and placement, never the waveform.
class Texture {
    using Pair = std::array<float, 2>;
    static float tame(float x) {
        const float excess = std::abs(x)-.12f;
        return excess > 0 ? std::copysign(.12f+excess/(1.f+10.f*excess), x) : x;
    }
    struct Clip {
        Sample pcm{};
        float gain = 0;

        void load(Sample s, float target, float eventsPerSecond) {
            pcm = s;
            double energy = 0;
            for (std::size_t i = 0; i < pcm.size; ++i) {
                const double x = pcm.data[i] / 32768.;
                energy += x*x;
            }
            // Calibrate once for each recording's crest factor and event rate.
            const double power = energy * eventsPerSecond / sampleRatePCM;
            gain = power > 1.e-12 ? std::min(4.f, target / float(std::sqrt(power))) : 0.f;
            // Sparse vinyl pops and bright transients lose more energy to
            // peak control and interpolation. Estimate it at 2x before play.
            for (int pass = 0; pass < 2 && gain > 0; ++pass) {
                double sum = 0;
                float previous = 0;
                for (std::size_t i = 0; i < pcm.size; ++i) {
                    const float x = gain * pcm.data[i] / 32768.f;
                    const float a = tame(x), b = tame(.5f*(x+previous));
                    sum += a*a + b*b;
                    previous = x;
                }
                const float rms = float(std::sqrt(sum*eventsPerSecond/(2*sampleRatePCM)));
                if (rms < 1.e-6f || std::abs(rms-target) < .0005f) break;
                gain = std::min(4.f, gain*target/rms);
            }
        }
    };

    struct Voice {
        Sample pcm{};
        double position = 0, step = 0, offset = 0;
        float gain = 0, pan = 0, drift = 0, attack = 0, release = 0;
        int age = 0, duration = 0;

        void mix(Pair& out) {
            const float fade = std::min({1.f, age*attack, (duration-1-age)*release});
            const float volume = gain * fade*fade * (3-2*fade);
            const float x = pcm.read(position);
            const float side = (pan + drift*age)*x + (offset > 0 ? .22f*pcm.read(position-offset) : 0.f);
            out[0] += volume * (x-side);
            out[1] += volume * (x+side);
            position += step;
            ++age;
        }
    };

    struct Ambience {
        float speed, pitchRange, spacing, jitter, width, delayMs;
    };
    static constexpr Ambience ambience(Style style) {
        switch (style) {
        case Aero:  return {1.03f,.08f, .89f,.13f,.41f,11};
        case Dream: return { .94f,.035f,.77f,.08f,.34f,21};
        case Weird: return {1.00f,.11f,1.01f,.22f,.50f, 7};
        default:    return { .97f,.025f,.91f,.07f,.22f,15}; // Vapor
        }
    }

    Style kind = Aero;
    Clip main{}, hat{};
    std::array<Voice, 16> voices{};
    int active = 0, countdown = 0, lastStep = -1;
    uint32_t seed = 0, events = 0;
    float rate = 48000, level = 0, slew = 0;
    bool loaded = false;

    float variation() {
        seed = 1664525u*seed + 1013904223u;
        return float(seed >> 8) / 8388608.f - 1.f;
    }
    void start(const Clip& clip, float speed, float velocity, float pan, float spreadMs = 0) {
        if (clip.gain <= 0 || active == int(voices.size())) return;
        auto& v = voices[active++];
        v = {};
        v.pcm = clip.pcm;
        v.step = double(sampleRatePCM) * speed / rate;
        v.duration = std::max(1, int(double(v.pcm.size) / v.step));
        v.gain = velocity * clip.gain;
        v.pan = pan;
        v.offset = spreadMs * (.001 * sampleRatePCM);
        if (spreadMs > 0) {
            v.drift = -2.f*pan / v.duration;
            v.attack = 1.f / (.006f*rate);
            v.release = 1.f / (.055f*rate);
        } else {
            v.attack = 1.f / (.0002f*rate);
            v.release = 1.f / (.007f*rate);
        }
    }
    void scatter() {
        if (countdown-- > 0) return;
        const auto a = ambience(kind);
        const float speed = a.speed + a.pitchRange * variation();
        const float pan = (events++ & 1 ? -a.width : a.width) * (1 + .18f*variation());
        start(main, speed, 1.f + .07f*variation(), pan, a.delayMs);
        const auto span = double(main.pcm.size)*rate / (sampleRatePCM*speed);
        countdown = int(span * (a.spacing + a.jitter*variation()));
    }
    void drums(double beat) {
        // Eight subdivisions per quarter. Never retrigger a hit half way
        // through a subdivision after a host seek or a silent passage.
        const double slot = (beat-std::floor(beat/4.)*4.)*8.;
        const int step = int(slot) & 31;
        if (step == lastStep) return;
        lastStep = step;
        if (slot-std::floor(slot) > .02) return;
        if (kind == Synth) {
            if (step == 8 || step == 24)
                start(main, step == 8 ? 1.f : .985f, step == 8 ? 1.f : .96f, 0);
            return;
        }
        // Two accented snares, ghost notes, a closing roll and offset hats.
        constexpr int snare[32]{
            0,0,0,0, 0,0,26,0, 100,0,0,0, 0,0,43,32,
            0,0,0,0, 0,0,31,0,  95,0,0,0, 56,35,47,64
        };
        constexpr int hats[32]{
            85,0,40,0, 73,0,0,0, 54,0,47,0, 81,0,0,34,
            76,0,0,0,  89,0,43,0, 46,0,0,0, 71,0,0,0
        };
        if (snare[step]) {
            const float speed = 1.f+.045f*variation();
            start(main, speed, .01f*snare[step], .13f*variation());
        }
        if (hats[step]) {
            const float speed = 1.f+.08f*variation();
            start(hat, speed, .01f*hats[step], .3f*variation());
        }
    }

public:
    void prepare(Style style) {
        if (loaded && kind == style) return;
        kind = style;
        loaded = true;
        const Sample s = sample(103, style);
        hat = {};
        if (style == Synth) main.load(s, .021f, 1.f);
        else if (style == Breaks) {
            main.load(s, .017f, 1.8f);
            hat.load(sample(104, style), .011f, 2.8f);
        } else {
            const auto a = ambience(style);
            const float frequency = s.size ? sampleRatePCM*a.speed/(float(s.size)*a.spacing) : 0;
            main.load(s, .019f, frequency);
        }
    }

    void reset(Style style, float sampleRate) {
        if (!loaded || style != kind) prepare(style);
        rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.f, 768000.f) : 48000.f;
        slew = 1 - std::exp(-1.f/(.002f*rate));
        level = 0;
        seed = 0x714d41u;
        events = 0;
        countdown = active = 0;
        lastStep = -1;
    }
    Pair next(float envelope, double beatPhase) {
        if (!(envelope > 1.e-7f) || !std::isfinite(envelope)) {
            level = 0;
            active = countdown = 0;
            lastStep = -1;
            return {};
        }
        const float env = std::min(envelope, 1.f);
        level += slew * (1.35f*env/(.09f+env) - level);
        if (kind == Synth || kind == Breaks) {
            if (std::isfinite(beatPhase)) drums(beatPhase);
        } else if (main.gain > 0) scatter();
        Pair out{};
        for (int i = 0; i < active;) {
            auto& v = voices[i];
            v.mix(out);
            if (v.age >= v.duration) v = voices[--active];
            else ++i;
        }
        for (float& x : out) x = tame(x*level);
        return out;
    }
};
} // namespace yota
