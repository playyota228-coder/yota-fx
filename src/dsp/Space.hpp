// The "Space" side: a modulated 8-line feedback delay network reverb with octave shimmer, and a tape ping-pong echo.
#pragma once
#include "Util.hpp"

namespace yh {

inline void hadamard8(float* x) {
  for (int h = 1; h < 8; h <<= 1)
    for (int i = 0; i < 8; i += h * 2)
      for (int j = i; j < i + h; ++j) {
        const float a = x[j], b = x[j + h];
        x[j] = a + b;
        x[j + h] = a - b;
      }
  constexpr float s = 0.35355339f;
  for (int i = 0; i < 8; ++i) x[i] *= s;
}

// One diffusion step: eight short delays, an orthogonal mix and polarity flips.
struct Diffuser {
  DelayLine d[8];
  int len[8] = {};
  float sgn[8] = {};
  void prepare(float ms, float fs, uint32_t seed) {
    Rng r(seed);
    for (int i = 0; i < 8; ++i) {
      const float lo = ms * (float)i / 8.f, hi = ms * (float)(i + 1) / 8.f;
      len[i] = std::max(1, (int)((lo + r.uni() * (hi - lo)) * 0.001f * fs));
      d[i].init(len[i] + 2);
      sgn[i] = (r.next() & 1u) ? -1.f : 1.f;
    }
  }
  void reset() { for (auto& x : d) x.clear(); }
  inline void process(float* x) {
    float y[8];
    for (int i = 0; i < 8; ++i) { d[i].push(x[i]); y[i] = d[i].tap(len[i]); }
    hadamard8(y);
    for (int i = 0; i < 8; ++i) x[i] = y[i] * sgn[i];
  }
};

// Octave-up pitch shifter: two Hann-windowed read heads sliding through a short buffer.
struct Octaver {
  DelayLine buf;
  float grain = 3000.f, phase = 0.f, inc = 0.f;
  void prepare(float fs) {
    grain = 0.065f * fs;
    buf.init((int)grain + 8);
    inc = 1.f / grain;
    phase = 0.f;
  }
  void reset() { buf.clear(); phase = 0.f; }
  inline float process(float x) {
    buf.push(x);
    phase += inc;
    if (phase >= 1.f) phase -= 1.f;
    float p2 = phase + 0.5f;
    if (p2 >= 1.f) p2 -= 1.f;
    float w1 = std::sin(kPi * phase);
    w1 *= w1;
    return buf.read((1.f - phase) * grain + 1.f) * w1 + buf.read((1.f - p2) * grain + 1.f) * (1.f - w1);
  }
};

class Reverb {
 public:
  static constexpr int N = 8;

  void prepare(float sampleRate) {
    fs = sampleRate;
    preL.init((int)(0.25f * fs));
    preR.init((int)(0.25f * fs));
    static const float diffMs[4] = {7.f, 13.f, 21.f, 33.f};
    for (int s = 0; s < 4; ++s) diff[s].prepare(diffMs[s], fs, 0xC0FFEEu + 977u * (uint32_t)s);
    static const float baseMs[N] = {37.3f, 44.9f, 52.1f, 60.7f, 67.9f, 76.3f, 83.1f, 91.7f};
    for (int i = 0; i < N; ++i) {
      base[i] = baseMs[i] * 0.001f * fs;
      line[i].init((int)(base[i] * kMaxScale + 0.004f * fs) + 8);
      lfoInc[i] = (0.11f + 0.1f * (float)i) / fs;
      lfoPh[i] = 0.137f * (float)i;
    }
    oct.prepare(fs);
    shimHp.set(520.f, 0.7f, fs);
    shimLp.set(7500.f, 0.7f, fs);
    reset();
  }

  void reset() {
    preL.clear(); preR.clear();
    for (auto& d : diff) d.reset();
    for (int i = 0; i < N; ++i) { line[i].clear(); damp[i].reset(); cur[i] = lenS[i] = base[i]; step[i] = 0.f; }
    oct.reset(); shimHp.reset(); shimLp.reset();
    shimFb = 0.f;
    preCur = 1.f;
    energy = 0.f;
  }

  // Once per control block of m samples. scale 0.35..1.6, decay = T60 seconds.
  void control(int m, float scale, float decaySec, float dampHz, float preMs, float shimmer) {
    scale = clampf(scale, 0.3f, kMaxScale);
    const float sa = 1.f - std::exp(-(float)m / (0.35f * fs));   // size glides, so turning Size bends pitch gently
    const float depth = 0.00045f * fs * (0.6f + 0.4f * scale);
    float gsum = 0.f;
    for (int i = 0; i < N; ++i) {
      lenS[i] += (base[i] * scale - lenS[i]) * sa;
      lfoPh[i] += lfoInc[i] * (float)m;
      if (lfoPh[i] >= 1.f) lfoPh[i] -= 1.f;
      const float target = lenS[i] + depth * std::sin(kTwoPi * lfoPh[i]);
      step[i] = (target - cur[i]) / (float)m;
      gain[i] = std::pow(10.f, -3.f * (lenS[i] + 1.f) / (decaySec * fs));
      gsum += gain[i] * gain[i];
      damp[i].setCutoff(dampHz, fs);
    }
    // Keep loudness roughly steady between short and long decays.
    const float g2 = gsum / (float)N;
    outGain = 0.55f * std::pow(std::max(1.f - g2, 0.002f), 0.32f);
    const float preT = std::max(1.f, preMs * 0.001f * fs);
    preStep = (preT - preCur) / (float)m;
    shimAmt = shimmer;
  }

  inline void tick(float inL, float inR, float& outL, float& outR) {
    preL.push(inL);
    preR.push(inR);
    const float a = preL.read(preCur), b = preR.read(preCur);
    preCur += preStep;
    float x[N];
    const float sh = shimFb;
    for (int i = 0; i < N; ++i) x[i] = ((i & 1) ? b : a) * 0.5f + ((i & 2) ? sh : -sh) * 0.35f;
    for (auto& d : diff) d.process(x);
    float y[N];
    float sum = 0.f;
    for (int i = 0; i < N; ++i) {
      y[i] = damp[i].process(line[i].read(cur[i])) * gain[i];
      cur[i] += step[i];
      sum += y[i];
    }
    const float s = sum * 0.25f;   // Householder reflection: y - (2/N) * sum
    for (int i = 0; i < N; ++i) line[i].push(x[i] + y[i] - s);
    const float l = y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7];
    const float r = y[0] + y[1] - y[2] - y[3] + y[4] + y[5] - y[6] - y[7];
    outL = l * outGain;
    outR = r * outGain;
    energy += 0.0005f * (outL * outL + outR * outR - energy);
    if (shimAmt > 0.0005f) {
      float o = oct.process(sum * 0.3f);
      o = shimLp.tick(shimHp.tick(o).hp).lp;
      shimFb = fastTanh(o * shimAmt * shimNorm);
    } else {
      shimFb = 0.f;
    }
  }

  float level() const { return energy; }

 private:
  static constexpr float kMaxScale = 1.7f;
  float fs = 48000.f;
  DelayLine preL, preR;
  float preCur = 1.f, preStep = 0.f;
  Diffuser diff[4];
  DelayLine line[N];
  OnePole damp[N];
  float base[N] = {}, lenS[N] = {}, cur[N] = {}, step[N] = {}, gain[N] = {}, lfoPh[N] = {}, lfoInc[N] = {};
  Octaver oct;
  Svf shimHp, shimLp;
  float shimFb = 0.f, shimAmt = 0.f, shimNorm = 0.f, outGain = 0.3f, energy = 0.f;
};

// Ping-pong tape echo: feedback darkens, saturates and wobbles a little on every repeat.
class Echo {
 public:
  void prepare(float sampleRate, float maxSeconds) {
    fs = sampleRate;
    l.init((int)(maxSeconds * fs) + 16);
    r.init((int)(maxSeconds * fs) + 16);
    maxS = maxSeconds * fs;
    hpL.set(170.f, 0.6f, fs); hpR.set(170.f, 0.6f, fs);
    lpL.set(4200.f, 0.6f, fs); lpR.set(4200.f, 0.6f, fs);
    glide = 1.f - std::exp(-1.f / (0.09f * fs));
    reset();
  }
  void reset() {
    l.clear(); r.clear();
    hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset();
    cur = target > 0.f ? target : 0.25f * fs;
    energy = 0.f;
  }
  void control(float timeSamples, float feedback, float dt) {
    target = clampf(timeSamples, 64.f, maxS - 64.f);
    if (cur <= 0.f) cur = target;
    fb = feedback;
    wobble = wob.tick(dt) * 0.0006f * fs;
  }
  inline void tick(float in, float& outL, float& outR) {
    cur += (target + wobble - cur) * glide;
    const float t = cur;
    const float dl = l.read(t), dr = r.read(t);
    const float toL = lpL.tick(hpL.tick(dr).hp).lp;
    const float toR = lpR.tick(hpR.tick(dl).hp).lp;
    l.push(in + fastTanh(fb * toL * 1.2f) * 0.8333f);
    r.push(fastTanh(fb * toR * 1.2f) * 0.8333f);
    outL = dl;
    outR = dr;
    energy += 0.0005f * (dl * dl + dr * dr - energy);
  }
  float level() const { return energy; }

 private:
  float fs = 48000.f, maxS = 1.f, cur = 0.f, target = 0.f, glide = 0.001f, fb = 0.f, wobble = 0.f, energy = 0.f;
  DelayLine l, r;
  Svf hpL, hpR, lpL, lpR;
  Drift wob{0x3E1A77u, 0.4f, 0.8f};
};

}  // namespace yh
