// The "Haze" side: tape wow and flutter, tape saturation, sampler crush, vinyl dust.
#pragma once
#include "Util.hpp"

namespace yh {

// Wow (slow pitch sway) and flutter (fast shimmer) as delay offsets in samples.
// Both channels share the motion, like two tracks on one tape; a small azimuth wander keeps it alive in stereo.
struct WowFlutter {
  float fs = 48000.f, t = 0.f;
  Drift wowDrift{0x51ED27u, 0.7f, 1.3f}, azimuth{0x2F6B1Du, 1.5f, 2.5f}, flutDrift{0x7A3C55u, 0.2f, 0.4f};
  float phase = 0.f;   // 0..1 position of the slow wow cycle, exported for the reels on the panel

  void prepare(float sampleRate) { fs = sampleRate; t = 0.f; }
  // dt seconds since the last call; wowSamples/flutSamples are peak depths.
  void tick(float dt, float wowSamples, float flutSamples, float& offL, float& offR) {
    t += dt;
    if (t > 3600.f) t -= 3600.f;
    constexpr float fw = 0.55f;
    const float w = 0.6f * std::sin(kTwoPi * fw * t) + 0.4f * wowDrift.tick(dt);
    const float fd = 0.5f + 0.5f * flutDrift.tick(dt);
    const float f = 0.65f * std::sin(kTwoPi * 6.2f * t) + 0.35f * fd * std::sin(kTwoPi * 9.1f * t + 1.3f);
    const float az = azimuth.tick(dt) * wowSamples * 0.04f;
    offL = w * wowSamples + f * flutSamples;
    offR = offL + az;
    phase = std::fmod(fw * t, 1.f);
  }
};

// tanh saturation with first-order antiderivative anti-aliasing. A small bias adds even harmonics like tape.
struct Saturator {
  double up = 0.0, Fp = 0.0;
  static inline double F(double x) {   // ln(cosh(x)), stable for large x
    const double a = std::fabs(x);
    return a + std::log1p(std::exp(-2.0 * a)) - 0.6931471805599453;
  }
  inline float process(float x, float bias, float offset) {
    const double u = (double)x + (double)bias;
    const double Fu = F(u);
    const double du = u - up;
    const double y = std::fabs(du) > 1e-6 ? (Fu - Fp) / du : std::tanh(0.5 * (u + up));
    up = u;
    Fp = Fu;
    return (float)y - offset;
  }
  void reset() { up = 0.0; Fp = 0.0; }
};

// Sample-and-hold rate reduction plus bit depth reduction.
struct Crusher {
  float phase = 1.f, held = 0.f;
  inline float process(float x, float ratio, float step) {
    phase += ratio;
    if (phase >= 1.f) { phase -= 1.f; held = x; }
    return step > 0.f ? std::floor(held / step + 0.5f) * step : held;
  }
  void reset() { phase = 1.f; held = 0.f; }
};

// Vinyl dust: crackle (tiny band-passed clicks), rare low pops and a soft hiss bed.
struct Dust {
  Rng rng{1};
  Svf crackHi, crackLo, pop, hissHp;
  OnePole hissLp;
  void prepare(float fs, uint32_t seed) {
    rng = Rng(seed);
    crackHi.set(4300.f, 0.9f, fs);
    crackLo.set(1900.f, 1.1f, fs);
    pop.set(420.f, 1.6f, fs);
    hissHp.set(450.f, 0.7f, fs);
    hissLp.setCutoff(6500.f, fs);
    reset();
  }
  void reset() { crackHi.reset(); crackLo.reset(); pop.reset(); hissHp.reset(); hissLp.reset(); }
  // Probabilities are per sample. Returns the dust sample; counts events for the panel.
  inline float tick(float clickProb, float popProb, float amp, float hissAmp, int& events) {
    float ih = 0.f, il = 0.f, ip = 0.f;
    if (rng.uni() < clickProb) {
      const float u = rng.uni();
      float a = amp * (0.06f + 0.94f * u * u * u);
      if (rng.next() & 1u) a = -a;
      if (rng.next() & 2u) ih = a; else il = a;
      ++events;
    }
    if (rng.uni() < popProb) {
      ip = amp * (5.f + 6.f * rng.uni());
      if (rng.next() & 1u) ip = -ip;
      ++events;
    }
    const float c = crackHi.tick(ih).bp + 1.3f * crackLo.tick(il).bp + 0.25f * ih;
    const float p = pop.tick(ip).bp;
    const float h = hissHp.tick(hissLp.process(rng.bi())).hp * hissAmp;
    return c + p + h;
  }
};

}  // namespace yh
