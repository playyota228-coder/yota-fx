// render in.wav out.wav [--preset N] [--set name=value ...] [--bpm 120] [--block 512] [--tail 2]
// Runs the Yota Haze engine offline, aligns the output for latency and prints level and CPU stats.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "../src/dsp/Engine.hpp"
#include "wav.hpp"

static float peakDb(const std::vector<float>& a, const std::vector<float>& b) {
  float p = 0.f;
  for (size_t i = 0; i < a.size(); ++i) p = std::max(p, std::max(std::fabs(a[i]), std::fabs(b[i])));
  return yh::gainToDb(p);
}
static float rmsDb(const std::vector<float>& a, const std::vector<float>& b) {
  double s = 0.0;
  for (size_t i = 0; i < a.size(); ++i) s += 0.5 * ((double)a[i] * a[i] + (double)b[i] * b[i]);
  return yh::gainToDb((float)std::sqrt(s / std::max<size_t>(1, a.size())));
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: render in.wav out.wav [--preset N] [--set name=value] [--bpm X] [--block N] [--tail S]\n");
    for (int i = 0; i < yh::kPresetCount; ++i) std::printf("  preset %d: %s\n", i, yh::preset(i).name);
    return 1;
  }
  Wav in;
  if (!readWav(argv[1], in)) { std::printf("cannot read %s\n", argv[1]); return 2; }
  yh::Engine eng;
  double bpm = 120.0;
  int block = 512;
  float tail = 2.f;
  for (int i = 3; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--preset" && i + 1 < argc) eng.loadPreset(std::atoi(argv[++i]));
    else if (a == "--bpm" && i + 1 < argc) bpm = std::atof(argv[++i]);
    else if (a == "--block" && i + 1 < argc) block = std::max(1, std::atoi(argv[++i]));
    else if (a == "--tail" && i + 1 < argc) tail = (float)std::atof(argv[++i]);
    else if (a == "--set" && i + 1 < argc) {
      const std::string kv = argv[++i];
      const size_t eq = kv.find('=');
      bool ok = false;
      for (int p = 0; p < yh::kParamCount && eq != std::string::npos; ++p)
        if (kv.compare(0, eq, yh::paramDef(p).symbol) == 0) { eng.setParam(p, (float)std::atof(kv.c_str() + eq + 1)); ok = true; }
      if (!ok) { std::printf("unknown parameter in %s\n", kv.c_str()); return 3; }
    }
  }
  eng.prepare(in.rate);
  const size_t lat = eng.latency(), n = in.l.size(), total = n + lat + (size_t)(tail * in.rate);
  std::vector<float> il(total, 0.f), ir(total, 0.f), ol(total), orr(total);
  std::copy(in.l.begin(), in.l.end(), il.begin());
  std::copy(in.r.begin(), in.r.end(), ir.begin());
  const auto t0 = std::chrono::steady_clock::now();
  for (size_t off = 0; off < total; off += (size_t)block) {
    const uint32_t m = (uint32_t)std::min<size_t>((size_t)block, total - off);
    eng.process(il.data() + off, ir.data() + off, ol.data() + off, orr.data() + off, m, bpm);
  }
  const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  size_t bad = 0;
  for (size_t i = 0; i < total; ++i) bad += !std::isfinite(ol[i]) + !std::isfinite(orr[i]);
  Wav out;
  out.rate = in.rate;
  out.l.assign(ol.begin() + lat, ol.end());
  out.r.assign(orr.begin() + lat, orr.end());
  if (!writeWav(argv[2], out)) { std::printf("cannot write %s\n", argv[2]); return 4; }
  std::vector<float> ol2(out.l.begin(), out.l.begin() + n), or2(out.r.begin(), out.r.begin() + n);
  std::printf("in  peak %6.2f dB  rms %6.2f dB\nout peak %6.2f dB  rms %6.2f dB  (tail %.1f s)\n",
              peakDb(in.l, in.r), rmsDb(in.l, in.r), peakDb(out.l, out.r), rmsDb(ol2, or2), tail);
  std::printf("nonfinite %zu  latency %zu  cpu %.2f%% of real time\n", bad, lat, 100.0 * sec / ((double)total / in.rate));
  return bad ? 5 : 0;
}
