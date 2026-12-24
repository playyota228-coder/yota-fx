// Panel spectrum: one 2048 point FFT of the output scope ring per frame, 40 log bands, smoothed for drawing.
#pragma once
#include <cmath>
#include <cstdint>

namespace yhui {

class Spectrum {
 public:
  static constexpr int N = 2048, kBars = 40;
  float bars[kBars] = {};   // 0..1, smoothed

  Spectrum() {
    for (int i = 0; i < N; ++i) win[i] = 0.5f - 0.5f * std::cos(2.f * 3.14159265f * (float)i / (float)N);
    for (int i = 0; i < N / 2; ++i) {
      cs[i] = std::cos(2.f * 3.14159265f * (float)i / (float)N);
      sn[i] = -std::sin(2.f * 3.14159265f * (float)i / (float)N);
    }
    int bits = 0;
    while ((1 << bits) < N) ++bits;
    for (int i = 0; i < N; ++i) {
      int r = 0;
      for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b);
      rev[i] = r;
    }
  }

  // ring: kScopeSize == N samples, pos: next write index (the oldest sample). dt: seconds since the last call.
  void update(const float* ring, uint32_t pos, float fs, float dt) {
    if (fs < 8000.f) fs = 48000.f;
    for (int i = 0; i < N; ++i) {
      const float x = ring[(pos + (uint32_t)i) & (N - 1)];
      re[rev[i]] = (std::isfinite(x) ? x : 0.f) * win[i];
      im[rev[i]] = 0.f;
    }
    for (int len = 2; len <= N; len <<= 1) {
      const int half = len >> 1, step = N / len;
      for (int s = 0; s < N; s += len) {
        for (int k = 0; k < half; ++k) {
          const float wr = cs[k * step], wi = sn[k * step];
          const int a = s + k, b = a + half;
          const float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
          re[b] = re[a] - tr;
          im[b] = im[a] - ti;
          re[a] += tr;
          im[a] += ti;
        }
      }
    }
    // Power per bin, scaled so a full scale sine reads 0 dB.
    const float norm = 16.f / ((float)N * (float)N);
    for (int k = 0; k < N / 2; ++k) pw[k] = (re[k] * re[k] + im[k] * im[k]) * norm;

    const float df = fs / (float)N;
    const float f0 = 32.f, f1 = 16000.f;
    for (int b = 0; b < kBars; ++b) {
      const float lo = f0 * std::pow(f1 / f0, (float)b / kBars), hi = f0 * std::pow(f1 / f0, (float)(b + 1) / kBars);
      const float fc = std::sqrt(lo * hi);
      int k0 = (int)std::ceil(lo / df), k1 = (int)std::floor(hi / df);
      float p;
      if (k1 < k0) {   // band narrower than a bin: interpolate at the centre
        const float kf = fc / df;
        const int k = (int)kf;
        const float u = kf - (float)k;
        p = pw[clampBin(k)] * (1.f - u) + pw[clampBin(k + 1)] * u;
      } else {
        p = 0.f;
        for (int k = k0; k <= k1; ++k) p += pw[clampBin(k)];
        p /= (float)(k1 - k0 + 1);
      }
      // Music falls about 4 dB per octave; tilt so a typical mix looks level.
      const float db = 10.f * std::log10(p + 1e-12f) + 4.f * std::log2(fc / 1000.f);
      float t = (db + 74.f) / 58.f;
      t = t < 0.f ? 0.f : (t > 1.f ? 1.f : t);
      float& v = bars[b];
      if (t > v) v += (t - v) * std::fmin(1.f, dt * 28.f);
      else v = std::fmax(t, v - dt * 0.9f);
    }
  }

 private:
  static int clampBin(int k) { return k < 1 ? 1 : (k > N / 2 - 1 ? N / 2 - 1 : k); }
  float win[N], cs[N / 2], sn[N / 2], re[N], im[N], pw[N / 2];
  int rev[N];
};

}  // namespace yhui
