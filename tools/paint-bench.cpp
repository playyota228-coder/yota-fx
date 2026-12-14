#include "Panel.hpp"
#define NOMINMAX
#include <windows.h>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {
constexpr int w = 792, h = 475;
constexpr int repeats = 250, changes = 60, warmup = 8;

// Top-down DIB: exercise the production HDC paint path without a window.
struct Surface {
    HDC dc = CreateCompatibleDC(nullptr);
    void* pixels = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;

    Surface() {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = -h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        if (dc) bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (bitmap) previous = SelectObject(dc, bitmap);
    }
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
    ~Surface() {
        if (previous) SelectObject(dc, previous);
        if (bitmap) DeleteObject(bitmap);
        if (dc) DeleteDC(dc);
    }

    // Read only the first dial, excluding the preset bar and numeric readout.
    uint32_t dialHash() const {
        const auto* rgb = static_cast<const uint32_t*>(pixels);
        uint32_t hash = 2166136261u;
        for (int y = 255 * h / yota::height; y < 355 * h / yota::height; ++y)
            for (int x = (yota::centers[0] - 50) * w / yota::width;
                 x < (yota::centers[0] + 50) * w / yota::width; ++x)
                hash = (hash ^ (rgb[y * w + x] & 0xffffffu)) * 16777619u;
        return hash;
    }
};

template<class Paint>
double measure(int frames, Paint paint) {
    for (int i = 0; i < warmup; ++i) paint(i);
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    for (int i = 0; i < frames; ++i) paint(i);
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count() / frames;
}
} // namespace

int main(int argc, char** argv) {
    namespace fs = std::filesystem;
    if (argc != 2) {
        std::fprintf(stderr, "Usage: paint-bench <art directory>\n");
        return 1;
    }
    Surface target;
    if (!target.previous || !target.pixels) {
        std::fprintf(stderr, "Could not create off-screen drawing surface\n");
        return 2;
    }

    std::printf("%dx%d, ms/frame, warmup %d, identical %d, moving %d\n", w, h, warmup, repeats, changes);
    double fixedSum = 0, movingSum = 0;
    for (int i = 0; i < yota::count; ++i) {
        const auto& spec = yota::specs[i];
        const auto file = std::string(spec.art) + ".png";
        const auto path = fs::path(argv[1]) / file;
        if (!fs::is_regular_file(path) || !fs::is_regular_file(path.parent_path() / ("knob-" + file))) {
            std::fprintf(stderr, "Missing artwork or knob for %s\n", spec.title);
            return 3;
        }
        yota::Panel panel(static_cast<yota::Style>(i), path.c_str());
        auto values = spec.presets[0].value;
        auto paint = [&](float position) {
            values[yota::A] = position;
            panel.paint(target.dc, w, h, values, yota::A, 0, false, false);
            GdiFlush();
        };
        const double fixed = measure(repeats, [&](int) { paint(0.f); });
        const auto start = target.dialHash();
        const double moving = measure(changes, [&](int frame) {
            paint(100.f * (frame + 1) / changes);
        });
        const auto finish = target.dialHash();
        paint(0.f);
        if (start == finish || start != target.dialHash()) {
            std::fprintf(stderr, "%s: knob did not change or return to its initial state\n", spec.title);
            return 4;
        }
        fixedSum += fixed;
        movingSum += moving;
        std::printf("%-15s identical %8.4f  moving %8.4f  dial %08x -> %08x\n",
                    spec.title, fixed, moving, unsigned(start), unsigned(finish));
    }
    std::printf("%-15s identical %8.4f  moving %8.4f\n", "Mean", fixedSum / yota::count, movingSum / yota::count);
}
