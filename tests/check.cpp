// Engine checks: stability at extreme settings, every sample rate and block size, exact bypass and Mix 0, clean tails.
#include <chrono>
#include <cstdio>
#include <vector>
#include "../src/dsp/Engine.hpp"

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); } } while (0)

struct Result { float peak = 0.f, tailRms = 0.f, earlyTail = 0.f; size_t bad = 0; double cpu = 0.0; };

// Pink-ish noise with a beat, then silence.
static Result runCase(yh::Engine& e, float fs, int block, float loudSec, float quietSec) {
  e.prepare(fs);
  const size_t nl = (size_t)(loudSec * fs), nq = (size_t)(quietSec * fs), n = nl + nq;
  std::vector<float> l(n, 0.f), r(n, 0.f), ol(n), orr(n);
  yh::Rng rng(99);
  float lp = 0.f;
  for (size_t i = 0; i < nl; ++i) {
    lp += 0.05f * (rng.bi() - lp);
    const float beat = std::fmod((float)i / fs, 0.5f) < 0.05f ? 0.9f : 0.25f;
    l[i] = (lp * 3.f + rng.bi() * 0.1f) * beat;
    r[i] = (lp * 3.f - rng.bi() * 0.1f) * beat;
  }
  const auto t0 = std::chrono::steady_clock::now();
  for (size_t off = 0; off < n; off += (size_t)block) {
    const uint32_t m = (uint32_t)std::min<size_t>((size_t)block, n - off);
    e.process(l.data() + off, r.data() + off, ol.data() + off, orr.data() + off, m, 120.0);
  }
  Result res;
  res.cpu = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / ((double)n / fs) * 100.0;
  double tail = 0.0, early = 0.0;
  const size_t tailStart = n - (size_t)fs, earlyStart = nl + (size_t)(fs * quietSec * 0.4f);
  for (size_t i = 0; i < n; ++i) {
    if (!std::isfinite(ol[i]) || !std::isfinite(orr[i])) { ++res.bad; continue; }
    res.peak = std::max(res.peak, std::max(std::fabs(ol[i]), std::fabs(orr[i])));
    if (i >= tailStart) tail += 0.5 * ((double)ol[i] * ol[i] + (double)orr[i] * orr[i]);
    if (i >= earlyStart && i < earlyStart + (size_t)fs) early += 0.5 * ((double)ol[i] * ol[i] + (double)orr[i] * orr[i]);
  }
  res.tailRms = yh::gainToDb((float)std::sqrt(tail / (double)fs));
  res.earlyTail = yh::gainToDb((float)std::sqrt(early / (double)fs));
  return res;
}

static void setAll(yh::Engine& e, std::initializer_list<std::pair<int, float>> kv) {
  for (auto& p : kv) e.setParam(p.first, p.second);
}

int main() {
  const float rates[] = {44100.f, 48000.f, 88200.f, 96000.f, 192000.f};
  const int blocks[] = {1, 7, 64, 512, 4096};

  // 1. Everything at maximum: must stay finite and bounded, and the tail must die out.
  for (float fs : rates) {
    yh::Engine e;
    setAll(e, {{yh::kHaze, 100}, {yh::kSpace, 100}, {yh::kDust, 100}, {yh::kEcho, 100}, {yh::kWow, 100}, {yh::kFlutter, 100},
               {yh::kDrive, 100}, {yh::kCrush, 100}, {yh::kSize, 100}, {yh::kDecay, 16}, {yh::kShimmer, 100}, {yh::kFeedback, 90},
               {yh::kEchoTime, 6}, {yh::kWidth, 150}, {yh::kOutput, 0}});
    const Result r = runCase(e, fs, 512, 10.f, 40.f);
    std::printf("max   %6.0f Hz  peak %5.2f  tail %7.1f dB (was %6.1f)  cpu %5.1f%%\n", fs, r.peak, r.tailRms, r.earlyTail, r.cpu);
    CHECK(r.bad == 0, "non-finite output at %g Hz", fs);
    CHECK(r.peak <= 1.0f, "peak %g above 0 dBFS at %g Hz", r.peak, fs);
    CHECK(r.tailRms < -60.f && r.tailRms < r.earlyTail - 12.f, "tail not dying: %g dB at the end, %g dB earlier, at %g Hz", r.tailRms, r.earlyTail, fs);
  }

  // 2. Every preset at every block size: finite, bounded.
  for (int p = 0; p < yh::kPresetCount; ++p)
    for (int b : blocks) {
      yh::Engine e;
      e.loadPreset(p);
      const Result r = runCase(e, 48000.f, b, 3.f, 8.f);
      CHECK(r.bad == 0 && r.peak <= 1.0f, "preset %d block %d: bad %zu peak %g", p, b, r.bad, r.peak);
    }

  // 3. Bypass and Mix 0 give the input back exactly, delayed by the reported latency.
  for (int mode = 0; mode < 2; ++mode) {
    yh::Engine e;
    e.loadPreset(3);
    if (mode == 0) e.setParam(yh::kBypass, 1.f); else e.setParam(yh::kMix, 0.f);
    e.prepare(48000.0);
    const int n = 48000, lat = (int)e.latency();
    std::vector<float> l(n), r(n), ol(n), orr(n);
    yh::Rng rng(5);
    for (int i = 0; i < n; ++i) { l[i] = rng.bi() * 0.5f; r[i] = rng.bi() * 0.5f; }
    e.process(l.data(), r.data(), ol.data(), orr.data(), n, 120.0);
    float err = 0.f;
    for (int i = lat; i < n; ++i) err = std::max(err, std::max(std::fabs(ol[i] - l[i - lat]), std::fabs(orr[i] - r[i - lat])));
    std::printf("%s max error %.2e (latency %d)\n", mode == 0 ? "bypass" : "mix 0 ", err, lat);
    CHECK(err < 1e-6f, "%s is not transparent: %g", mode == 0 ? "bypass" : "mix 0", err);
  }

  // 4. Silence in gives silence out once the tails are gone (no dust or hiss left over).
  {
    yh::Engine e;
    e.loadPreset(5);
    const Result r = runCase(e, 48000.f, 256, 2.f, 12.f);
    std::printf("dusty tail %.1f dB\n", r.tailRms);
    CHECK(r.tailRms < -90.f, "dust keeps playing in silence: %g dB", r.tailRms);
  }

  // 5. Default settings CPU at 48 kHz.
  {
    yh::Engine e;
    e.loadPreset(0);
    const Result r = runCase(e, 48000.f, 512, 20.f, 1.f);
    std::printf("cpu default %.2f%% of one core\n", r.cpu);
  }

  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
  return failures ? 1 : 0;
}
