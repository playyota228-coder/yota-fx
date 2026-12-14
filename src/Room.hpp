#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace yota {

class Room {
    using Pair = std::array<float, 2>;
    using Field = std::array<float, 8>;

    struct Delay {
        std::vector<float> data;
        int head = 0;

        void reset() {
            std::fill(data.begin(), data.end(), 0.f);
            head = 0;
        }
        void push(float x) {
            data[head] = x;
            if (++head == int(data.size())) head = 0;
        }
        float tap(int n) const {
            const int i = head - n;
            return data[i < 0 ? i + int(data.size()) : i];
        }
    };

    struct Line : Delay {
        int taps[4]{};
        float length = 0, ratio = 0, gain = 0, tone = 0, bass = 0;
        double phase = 0, step = 0;

        // The fixed output taps stay in tune. Only returning energy passes
        // through this slow, shallow modulation (under two cents per trip).
        float returning(float depth) {
            const float x = float(2 * phase - 1);
            phase += step;
            if (phase >= 1) phase -= 1;
            const float delay = length + depth * (4*x*(1-std::abs(x)));
            const int n = int(delay);
            const float a = tap(n);
            return a + (delay-n) * (tap(n+1)-a);
        }
    };

    Delay diffusion[4][8];
    Line lines[8];
    Pair inputBass{};
    float highPass = 0, dc = 0, depth = 0, lastFeedback = -1;

    static float smooth(float& s, float x, float k) {
        s += k * (x-s);
        if (std::abs(s) < 1.e-24f) s = 0;
        return s;
    }

    // Orthonormal eight-way scattering, preserving energy in each stage.
    static void scatter(Field& v) {
        for (int stride = 1; stride < 8; stride *= 2) {
            for (int base = 0; base < 8; base += 2*stride) {
                for (int j = base; j < base+stride; ++j) {
                    const float a = v[j], b = v[j+stride];
                    v[j] = a+b;
                    v[j+stride] = a-b;
                }
            }
        }
        for (float& x : v) x *= .35355339f;
    }

public:
    void prepare(float rate, bool large) {
        // Times in ms for the hall. Scale the entire geometry for the room.
        constexpr float spread[4][8] = {
            {.09f,.41f,.25f,.94f,.56f,.73f,1.28f,1.13f},
            {1.75f,.82f,2.36f,.28f,3.13f,1.24f,2.91f,2.05f},
            {5.13f,3.64f,.52f,6.94f,2.66f,1.51f,4.52f,5.88f},
            {10.76f,1.95f,14.42f,6.79f,9.11f,12.23f,3.77f,5.14f}
        };
        // Loop length, first L/R taps, second L/R taps, motion frequency (Hz).
        constexpr float path[8][6] = {
            {49.17f,  8.61f,25.63f,42.61f,44.57f,.187f},
            {56.81f, 19.43f, 7.49f,49.14f,39.11f,.421f},
            {64.61f, 29.65f,14.08f,59.32f,55.12f,.339f},
            {71.37f, 12.77f,31.45f,64.44f,61.04f,.213f},
            {80.93f, 33.24f,20.21f,54.83f,73.15f,.561f},
            {88.61f, 22.17f,40.27f,72.55f,67.09f,.281f},
            {99.41f, 38.58f,10.28f,80.26f,85.15f,.487f},
            {115.01f,16.73f,34.51f,90.23f,49.12f,.594f}
        };
        const float scale = rate * .001f * (large ? 1.f : .65f/1.6f);
        depth = scale * .23f;
        highPass = 1 - std::exp(-6.2831853f * 65 / rate);
        dc = 1 - std::exp(-6.2831853f * 6 / rate);
        for (int i = 0; i < 8; ++i) {
            for (int j = 0; j < 4; ++j)
                diffusion[j][i].data.resize(std::max(1, int(spread[j][i]*scale + .5f)));
            auto& line = lines[i];
            line.length = scale * path[i][0];
            line.ratio = path[i][0] / 78.24f;
            line.data.resize(int(line.length + depth) + 2);
            for (int j = 0; j < 4; ++j) line.taps[j] = int(scale * path[i][j+1] + .5f);
            line.step = double(path[i][5]) / rate;
        }
        clear();
    }

    void clear() {
        for (auto& stage : diffusion) for (auto& d : stage) d.reset();
        for (int i = 0; i < 8; ++i) {
            auto& line = lines[i];
            line.reset();
            line.phase = ((i*5) % 8) * .125;
            line.bass = line.tone = 0;
        }
        inputBass = {};
        lastFeedback = -1;
    }

    std::array<float, 2> process(std::array<float, 2> in, float feedback, float hf) {
        // feedback describes attenuation over 78.24 ms (31.785 ms for Aero).
        // Longer paths need proportionally more loss for the same decay time.
        if (feedback != lastFeedback) {
            lastFeedback = feedback;
            for (auto& line : lines)
                line.gain = std::pow(std::clamp(feedback, 0.f, .98f), line.ratio);
        }
        const float left = in[0] - smooth(inputBass[0], in[0], highPass);
        const float right = in[1] - smooth(inputBass[1], in[1], highPass);
        Field seed{left,-right,-left,right,right,left,left,right};
        for (auto& stage : diffusion) {
            for (int i = 0; i < 8; ++i) {
                auto& d = stage[i];
                const float delayed = d.data[d.head];
                d.push(seed[i]);
                seed[i] = delayed;
            }
            scatter(seed);
        }

        Field returning{};
        Pair out{};
        for (int i = 0; i < 8; ++i) {
            auto& d = lines[i];
            const float x = d.returning(depth);
            returning[i] = d.gain * (x - smooth(d.bass, x, dc));
            const float a = (i & 1) ? -1.f : 1.f;
            const float b = (i & 2) ? -1.f : 1.f;
            out[0] += a*d.tap(d.taps[0]) + b*d.tap(d.taps[2]);
            out[1] += b*d.tap(d.taps[1]) - a*d.tap(d.taps[3]);
        }
        scatter(returning);
        for (int i = 0; i < 8; ++i) {
            auto& d = lines[i];
            const float loop = returning[(5*i+3)&7] * ((i & 4) ? -1.f : 1.f);
            d.push(smooth(d.tone, seed[i] + loop, hf));
        }
        // Two .47 taps become sixteen decorrelated taps. Restore 0.5 dB
        // for the loss from high-pass filtering and fractional reads.
        return {.176f*out[0], .176f*out[1]};
    }
};

} // namespace yota
