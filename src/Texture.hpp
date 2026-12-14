#pragma once
#include "Styles.hpp"

namespace yota {

// All noise, grains and percussion are generated locally. Each instance owns
// its random streams so that resetting a project also resets its soundscape.
class Texture {
    using Pair = std::array<float, 2>;
    struct Grain {
        float phase = 0, step = 0, glide = 0;
        float tail = 0, fade = 0, decay = 0, attack = 0, pan = 0;
    };
    Style kind = Aero;
    float rate = 48000, level = 0, slew = 0;
    float lo = 0, hi = 0, norm = 1, brightness = 0, hit = 0, pan = 0;
    Pair low{}, high{}, held{};
    double time = 0;
    uint32_t events = 0x714d41u, noise = 0x394ad73u;
    int countdown = 0, hold = 0, index = 0, interval = 1;
    std::array<Grain, 6> grains{};

    static float random01(uint32_t& seed) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed >> 8) * (1.f / 16777216.f);
    }
    float random() { return random01(events); }
    float white() { return 2.f * random01(noise) - 1.f; }
    static float sine(float phase) { return std::sin(6.2831853f * phase); }
    float pole(float hz) const { return 1.f - std::exp(-6.2831853f * hz / rate); }

    // Normalize the difference of two one-pole filters driven by the same
    // uniform noise. This keeps the bed at a similar level across sample rates.
    void band(float lower, float upper) {
        lo = pole(lower);
        hi = pole(upper);
        norm = std::sqrt(3.f / (hi / (2 - hi) + lo / (2 - lo)
                              - 2 * hi * lo / (hi + lo - hi * lo)));
    }
    Pair bed() {
        const float mid = white();
        Pair out{};
        for (int j = 0; j < 2; ++j) {
            const float x = .6f * mid + .8f * white();
            low[j] += lo * (x - low[j]);
            high[j] += hi * (x - high[j]);
            out[j] = norm * (high[j] - low[j]);
        }
        return out;
    }
    void scatter(Pair& out, bool water) {
        if (--countdown <= 0) {
            // Bubbles rise in pitch as they collapse. Dust uses slower
            // attacks with a smaller, randomly directed pitch drift.
            Grain& g = grains[index];
            index = (index + 1) % int(grains.size());
            const float size = random();
            const float freq = water ? 430 + 1370 * size * size : 2250 + 3700 * size;
            g.step = std::min(.32f, freq / rate);
            g.glide = water ? .46f : .09f * (random() - .5f);
            g.phase = 0;
            g.fade = g.tail = 1;
            g.attack = std::exp(-1.f / (rate * (water ? .0016f : .015f)));
            g.decay = std::exp(-1.f / (rate * (water ? .038f - .02f * size : .069f)));
            g.pan = random() * 1.3f - .65f;
            countdown = int(rate * (.028f + random() * (water ? .112f : .083f)));
        }
        float air = 0;
        Pair tones{};
        for (auto& g : grains) {
            if (g.tail < .0001f) continue;
            g.tail *= g.decay;
            g.fade = g.fade > .000001f ? g.fade * g.attack : 0.f;
            g.phase += g.step * (1.f + g.glide * (1.f - g.tail));
            if (g.phase >= 1.f) g.phase -= 1.f;
            const float amp = g.tail - g.fade;
            const float tone = amp * sine(g.phase);
            tones[0] += tone * (1 - g.pan);
            tones[1] += tone * (1 + g.pan);
            air += amp;
        }
        const float wash = water ? .010f + .022f * air : .017f + .010f * air;
        for (int j = 0; j < 2; ++j)
            out[j] = wash * out[j] + (water ? .089f : .046f) * tones[j];
    }

public:
    void reset(Style style, float sampleRate) {
        *this = Texture{};
        kind = style;
        if (std::isfinite(sampleRate)) rate = std::clamp(sampleRate, 8000.f, 768000.f);
        slew = pole(55);
        switch (kind) {
        case Aero: band(680, 5100); break;
        case Dream: band(1450, 4350); break;
        case Weird: band(420, 9200); break;
        case Synth: band(80, 570); break;
        case Breaks: band(1100, 7700); break;
        case Vapor: band(85, 1650); break;
        default: break;
        }
    }

    Pair next(float envelope, double beatPhase) {
        if (!(envelope > 1e-10f) || !std::isfinite(envelope)) {
            level = 0;
            return {};
        }
        const float env = std::min(envelope, 1.f);
        level += slew * (1.6f * env / (.18f + env) - level);
        time += 1. / rate;
        // Wrap on a whole number of rotations or TV modulation cycles.
        const double cycle = kind == Vapor ? 1.8 : 10.;
        if (time >= cycle) time -= cycle;
        const float seconds = float(time);
        Pair out = bed();
        switch (kind) {
        case Aero:
        case Dream:
            scatter(out, kind == Aero);
            break;
        case Weird: {
            // Irregular bursts of coarse static with a faint frame-rate buzz.
            if (--countdown <= 0) {
                brightness = .015f + .020f * random();
                interval = 1 + int(rate * (.00007f + .00053f * random()));
                countdown = int(rate * (.018f + .17f * random()));
            }
            if (--hold <= 0) { held = {white(),white()}; hold = interval; }
            hit += slew * (brightness - hit);
            const float gate = 1.f + .24f * sine(50 * seconds) + .17f * sine(2.7f * seconds);
            for (int j = 0; j < 2; ++j)
                out[j] = hit * gate * (out[j] + 1.07f * held[j]);
            break;
        }
        case Synth: {
            // Rounded eighth-note pulses from filtered noise, without a root note.
            const double eighth = beatPhase * 2;
            const float x = float(eighth - std::floor(eighth));
            const float pulse = x * (1 - x) * (1 - x) * (1 - x) * 9.48f;
            const float amp = .006f + pulse * (.043f + .009f * sine(float(beatPhase) + .25f));
            for (int j = 0; j < 2; ++j) out[j] *= amp;
            break;
        }
        case Breaks: {
            constexpr float accents[16]{1,.4f,.7f,.52f, .96f,.42f,.77f,.6f,
                                         .82f,.53f,.9f,.42f, 1,.72f,.61f,.87f};
            const double slot = 4 * beatPhase;
            const int step = int(slot) & 15;
            const float x = float(slot - std::floor(slot));
            const float pos = (step == 7 || step >= 14) ? x * 2 - std::floor(x * 2) : x;
            const float decay = 1.f - pos;
            const float amp = accents[step] * std::min(pos * 68, 1.f) * decay * decay * decay;
            const float tick = sine((step % 2 ? 86.f : 45.f) * pos / (1 + pos * 4));
            const float side = step % 2 ? .24f : -.24f;
            for (int j = 0; j < 2; ++j)
                out[j] = amp * (.102f * out[j] + .088f * tick) * (1 + (j ? side : -side));
            break;
        }
        case Vapor: {
            // A record turns at 33 1/3 rpm. Short splashes of surface noise
            // and individual signed impulses sit above the slower swish.
            if (--countdown <= 0) {
                hit = .065f + .14f * random();
                pan = .57f * (2 * random() - 1);
                brightness = white();
                countdown = int(rate * (.008f + .19f * random()));
            }
            const float hiss = .026f + .004f * sine(float(time) / 1.8f);
            const float click = hit * (.6f * white() + brightness);
            out[0] = hiss * out[0] + click * (1 - pan);
            out[1] = hiss * out[1] + click * (1 + pan);
            hit = hit > .00001f ? hit * (1.f - 1600.f / rate) : 0;
            brightness = std::abs(brightness) > .00001f ? brightness * .8f : 0.f;
            break;
        }
        default: return {};
        }
        for (auto& sample : out) {
            const float x = sample * level;
            sample = x / std::sqrt(1.f + 34.f * x * x);
        }
        return out;
    }
};
} // namespace yota
