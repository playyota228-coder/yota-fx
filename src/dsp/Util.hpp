// Small DSP building blocks shared by every stage. No dependencies outside the standard library.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace yh {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float dbToGain(float db) { return std::pow(10.f, db * 0.05f); }
inline float gainToDb(float g) { return 20.f * std::log10(std::max(g, 1e-9f)); }
inline float logLerp(float a, float b, float t) { return a * std::pow(b / a, t); }
inline float smoothstepf(float a, float b, float x) {
  const float t = clampf((x - a) / (b - a), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

// Transparent below -0.5 dBFS, then bends smoothly towards the ceiling (C1 continuous at the knee).
inline float softClip(float x) {
  constexpr float knee = 0.944f, room = 0.996f - 0.944f;
  const float a = std::fabs(x);
  if (a <= knee) return x;
  const float y = knee + room * std::tanh((a - knee) / room);
  return x < 0.f ? -y : y;
}

// Pade tanh, exact enough for feedback paths and far cheaper than std::tanh.
inline float fastTanh(float x) {
  x = clampf(x, -3.f, 3.f);
  const float x2 = x * x;
  return x * (27.f + x2) / (27.f + 9.f * x2);
}

struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
  inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  inline float uni() { return (next() >> 8) * (1.f / 16777216.f); }  // [0, 1)
  inline float bi() { return uni() * 2.f - 1.f; }                       // [-1, 1)
};

struct OnePole {
  float a = 0.f, z = 0.f;
  void setTime(float seconds, float rate) { a = seconds <= 0.f ? 0.f : std::exp(-1.f / (seconds * rate)); }
  void setCutoff(float hz, float fs) { a = std::exp(-kTwoPi * hz / fs); }
  inline float process(float x) { z = x + a * (z - x); return z; }
  void reset(float v = 0.f) { z = v; }
};

// Topology-preserving state variable filter (Zavalishin): stays clean when the cutoff moves.
struct Svf {
  float g = 0.f, k = 1.414f, a1 = 0.f, a2 = 0.f, a3 = 0.f, ic1 = 0.f, ic2 = 0.f;
  struct Out { float lp, bp, hp; };   // bp has unit gain at the centre
  void set(float hz, float q, float fs) {
    hz = clampf(hz, 5.f, fs * 0.49f);
    g = std::tan(kPi * hz / fs);
    k = 1.f / q;
    a1 = 1.f / (1.f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
  }
  inline Out tick(float x) {
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.f * v1 - ic1;
    ic2 = 2.f * v2 - ic2;
    return { v2, k * v1, x - k * v1 - v2 };
  }
  void reset() { ic1 = ic2 = 0.f; }
};

struct DcBlock {
  float r = 0.9995f, x1 = 0.f, y1 = 0.f;
  void prepare(float fs) { r = std::exp(-kTwoPi * 2.5f / fs); }
  inline float process(float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
  void reset() { x1 = y1 = 0.f; }
};

// Power-of-two ring buffer. tap(0) is the newest sample; read() takes a fractional delay >= 1.
struct DelayLine {
  std::vector<float> buf;
  int mask = 0, w = 0;
  void init(int minLen) {
    int n = 16;
    while (n < minLen + 8) n <<= 1;
    buf.assign(n, 0.f);
    mask = n - 1;
    w = 0;
  }
  void clear() { std::fill(buf.begin(), buf.end(), 0.f); }
  inline void push(float x) { w = (w + 1) & mask; buf[w] = x; }
  inline float tap(int d) const { return buf[(w - d) & mask]; }
  inline float read(float d) const {   // 4-point Hermite
    const int i = (int)d;
    const float f = d - (float)i;
    const float xm1 = tap(i - 1), x0 = tap(i), x1 = tap(i + 1), x2 = tap(i + 2);
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
  }
};

// Smooth random wander in [-1, 1]: cosine steps between random targets.
struct Drift {
  Rng rng;
  float a = 0.f, b = 0.f, t = 0.f, dur = 1.f, minDur, spanDur;
  explicit Drift(uint32_t seed, float minSeconds = 0.5f, float spanSeconds = 1.f)
      : rng(seed), minDur(minSeconds), spanDur(spanSeconds) { b = rng.bi(); }
  inline float tick(float dt) {
    t += dt;
    if (t >= dur) {
      t -= dur;
      a = b;
      b = rng.bi();
      dur = minDur + spanDur * rng.uni();
      if (t > dur) t = 0.f;
    }
    const float w = 0.5f - 0.5f * std::cos(kPi * t / dur);
    return a + (b - a) * w;
  }
};

// Linear ramp across one control block.
struct Ramp {
  float cur = 0.f, step = 0.f;
  void to(float v, int n) { step = (v - cur) / (float)n; }
  void jump(float v) { cur = v; step = 0.f; }
  inline float next() { cur += step; return cur; }
};

}  // namespace yh
