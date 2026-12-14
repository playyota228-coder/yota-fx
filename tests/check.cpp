#include "Engine.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
using namespace yota;
using Audio = std::array<std::vector<float>, 2>;
constexpr double tempo = 144.;
static_assert(presetCount == 8 && params == 18);
constexpr Values minimum{0, 0, 0, 0, -18, 0, 0, 1000, 0, 0, 40, 0, 0, 0, 0, 0, 0, 0};
constexpr Values maximum{100, 100, 100, 100, 6, 1, 1000, 20000, 200, 100, 1000, 100, 100, 100, 100, 100, 100, 100};

Audio signal(int rate, int frames) {
    Audio audio{std::vector<float>(frames), std::vector<float>(frames)};
    uint32_t seed = 1729;
    for (int i = 0; i < frames; ++i) {
        const double time = double(i) / rate;
        const float attack = float(std::exp(-5. * fract(time * tempo / 30.)));
        for (int ch = 0; ch < 2; ++ch) {
            seed = seed * 1664525u + 1013904223u;
            const float noise = float(seed >> 8) / 8388608.f - 1.f;
            audio[ch][i] = .19f * wave(73.42 * time) + .06f * noise
                + attack * (.31f * wave((ch ? 329.63 : 440.) * time) + .12f * noise);
        }
    }
    return audio;
}

double rmsDifference(const Audio& a, const Audio& b) {
    double total = 0.;
    for (int ch = 0; ch < 2; ++ch)
        for (size_t i = 0; i < a[ch].size(); ++i) {
            const double d = double(a[ch][i]) - b[ch][i];
            total += d * d;
        }
    return std::sqrt(total / (2 * a[0].size()));
}

void check(Style style, int rate, const Audio& input) {
    const auto& spec = specs[style];
    const auto normal = spec.presets[0].value;
    auto extreme = maximum;
    extreme[Bypass] = 0;
    auto require = [&](bool ok, const std::string& reason) {
        if (!ok)
            throw std::runtime_error(std::string(spec.title) + " at " +
                                     std::to_string(rate) + " Hz: " + reason);
    };

    Engine engine(style);
    engine.prepare(rate);
    auto run = [&](const Audio& src, const Values& knobs, uint32_t block,
                   bool inPlace = false, bool sync = false) {
        Audio dst = src;
        if (!inPlace)
            for (auto& channel : dst)
                std::fill(channel.begin(), channel.end(), std::numeric_limits<float>::quiet_NaN());
        const auto frames = static_cast<uint32_t>(src[0].size());
        for (uint32_t i = 0; i < frames; i += block) {
            float* out[]{dst[0].data() + i, dst[1].data() + i};
            const float* in[]{src[0].data() + i, src[1].data() + i};
            const double position = sync ? double(i) * tempo / (60. * rate) : -1.;
            engine.process(inPlace ? out : in, out, std::min(block, frames - i),
                           knobs, tempo, position);
        }
        for (const auto& channel : dst)
            for (float x : channel)
                if (!std::isfinite(x) || std::abs(x) > 32.f)
                    require(false, "non-finite, unwritten or runaway sample");
        return dst;
    };

    const auto frames = static_cast<uint32_t>(input[0].size());
    const auto wet = run(input, normal, frames);
    require(rmsDifference(wet, input) > .001, "factory sound is dry");
    engine.reset();
    require(run(input, normal, 137, true) == wet, "in-place or block-size mismatch");

    auto dry = extreme;
    dry[Mix] = dry[Output] = 0;
    auto bypassed = extreme;
    bypassed[Bypass] = 1;
    for (const auto& knobs : {dry, bypassed}) {
        engine.reset();
        require(run(input, knobs, 512) == input,
                knobs[Bypass] ? "bypass changed the signal" : "Mix=0 changed the signal");
    }

    engine.reset();
    const Audio silence{std::vector<float>(frames), std::vector<float>(frames)};
    require(run(silence, extreme, 128) == silence, "nonzero output after reset on silence");
    auto stress = input;
    stress[0][1] = std::numeric_limits<float>::infinity();
    stress[1][2] = std::numeric_limits<float>::quiet_NaN();
    run(stress, extreme, 257, true);
    run(silence, extreme, 512); // Exercise the feedback paths after hot input.
    if (rate != 48000) return;

    // Let smoothing finish after switching from extreme settings without resetting.
    const auto settled = run(input, dry, 257);
    for (int ch = 0; ch < 2; ++ch)
        require(std::equal(input[ch].begin() + rate / 4, input[ch].end(),
                           settled[ch].begin() + rate / 4), "dry transition did not settle");

    for (int p = 0; p < params; ++p)
        require(low(p) == minimum[p] && high(p) == maximum[p],
                std::string(label(spec, p)) + " range mismatch");

    for (int i = 0; i < presetCount; ++i) {
        const auto& preset = spec.presets[i];
        require(preset.name && preset.name[0], "missing preset " + std::to_string(i + 1));
        const std::string name = preset.name;
        for (int p = 0; p < params; ++p) {
            const float v = preset.value[p];
            require(v >= minimum[p] && v <= maximum[p], name + ": invalid " + label(spec, p));
        }
        require(preset.value[Bypass] == 0, name + ": bypass is on");
        require(preset.value[TextureLevel] == 0, name + ": texture must be opt-in");
        engine.reset();
        const auto sound = run(input, preset.value, 512);
        require(rmsDifference(sound, silence) > .001, name + ": silent output");
        require(rmsDifference(sound, input) > .001, name + ": unchanged input");
    }

    // A sharp drop in input level makes the ducking release audible on all styles.
    auto accents = input;
    for (auto& channel : accents)
        for (size_t i = 0; i < channel.size(); ++i)
            channel[i] *= (i % (rate / 2) < size_t(rate / 10)) ? 1.5f : .15f;

    for (int p = A; p < params; ++p) {
        if (p == Bypass) continue;
        auto left = normal, right = normal;
        if (p >= LowCut) left[Mix] = right[Mix] = 100;
        if (p == Release) left[Duck] = right[Duck] = 100;
        const auto& src = (p == Release || p == Duck) ? accents : input;
        left[p] = low(p);
        right[p] = high(p);
        engine.reset();
        const auto minSound = run(src, left, 256);
        engine.reset();
        const auto maxSound = run(src, right, 256);
        require(rmsDifference(minSound, maxSound) > ((p == Release || p >= D1) ? 1e-6 : .001),
                std::string(label(spec, p)) + " has no effect");
        if (p == StereoWidth) {
            require(rmsDifference(minSound, silence) > .001, "mono setting mutes the effect");
            for (size_t i = 0; i < minSound[0].size(); ++i)
                if (std::abs(minSound[0][i] - minSound[1][i]) > 1e-6f)
                    require(false, "StereoWidth=0 did not collapse fully wet audio to mono");
        }
    }
    if (style == Breaks) {
        engine.reset();
        const auto synced = run(input, normal, 113, false, true);
        require(rmsDifference(synced, wet) < 1e-5, "host beat position changed the slice grid");
    }
}
} // namespace

int main() {
    try {
        for (int rate : {44100, 48000, 96000}) {
            const auto input = signal(rate, rate == 48000 ? rate * 5 / 4 : rate * 3 / 4);
            for (int i = 0; i < yota::count; ++i)
                check(yota::Style(i), rate, input);
            std::cout << yota::count << " effects passed at " << rate << " Hz\n";
            if (rate == 48000)
                std::cout << yota::count * yota::presetCount << " factory presets passed\n";
        }
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
