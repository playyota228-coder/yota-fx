#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Styles.hpp"
#include <cstddef>
#ifdef YOTA_TEST_SAMPLES
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#else
#include <windows.h>
#endif

namespace yota {

// Little-endian mono PCM. An instance only borrows immutable sample data.
inline constexpr int sampleRatePCM = 24000;
struct Sample {
    const int16_t* data = nullptr;
    std::size_t size = 0;

    float read(double position) const {
        if (!(position >= 0 && position < double(size))) return 0;
        const auto i = std::size_t(position);
        const float a = data[i], b = i+1 < size ? data[i+1] : 0;
        return (a + float(position-double(i))*(b-a)) / 32768.f;
    }
};

inline Sample sample(int id, Style style = Aero) {
    if (id < 103 || id > 105) return {};
#ifdef YOTA_TEST_SAMPLES
    if (unsigned(style) >= count || (id == 104 && style != Breaks)) return {};
    static const auto files = [] {
        std::array<std::vector<int16_t>, count+2> clips;
        const auto directory = std::filesystem::u8path(YOTA_SAMPLE_DIR);
        for (int i = 0; i < count+2; ++i) {
            const char* key = i < count ? specs[i].art : (i == count ? "hat" : "click");
            std::ifstream f(directory / (std::string(key) + ".pcm"), std::ios::binary | std::ios::ate);
            const std::streamoff bytes = f.tellg();
            if (bytes <= 0 || bytes % 2) continue;
            clips[i].resize(std::size_t(bytes/2));
            f.seekg(0);
            if (!f.read(reinterpret_cast<char*>(clips[i].data()), bytes)) clips[i].clear();
        }
        return clips;
    }();
    const auto& pcm = files[id == 103 ? int(style) : count + id - 104];
    return {pcm.data(), pcm.size()};
#else
    (void)style; // Each VST3 module carries its own recordings.
    static const int anchor = 0;
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&anchor), &module)) return {};
    const auto resource = FindResourceW(module, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
    if (!resource) return {};
    const auto bytes = SizeofResource(module, resource);
    if (!bytes || bytes % 2) return {};
    const auto data = static_cast<const int16_t*>(LockResource(LoadResource(module, resource)));
    return data ? Sample{data, bytes/2} : Sample{};
#endif
}

} // namespace yota
