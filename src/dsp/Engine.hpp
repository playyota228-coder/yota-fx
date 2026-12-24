// Yota Haze engine: parameters, presets and the full stereo chain. Host independent (used by the plugin and the tools).
#pragma once
#include <atomic>
#include "Space.hpp"
#include "Tape.hpp"
#if defined(__SSE__) || defined(_M_X64) || defined(__x86_64__)
#include <xmmintrin.h>
#define YH_HAS_SSE 1
#endif

namespace yh {

enum ParamId : int {
  kHaze, kSpace, kDust, kEcho, kMix, kOutput,
  kWow, kFlutter, kDrive, kTone, kLowCut, kCrush,
  kSize, kDecay, kPreDelay, kShimmer, kDuck, kEchoTime, kFeedback, kWidth,
  kAutoGain, kBypass, kParamCount
};

enum ParamKind : int { kFloat = 0, kChoice = 1, kToggle = 2 };

struct ParamDef {
  const char* symbol;
  const char* name;
  const char* unit;
  float min, max, def;
  int kind;
  bool logScale;
};

inline const ParamDef& paramDef(int i) {
  static const ParamDef defs[kParamCount] = {
      {"haze", "Haze", "%", 0.f, 100.f, 40.f, kFloat, false},
      {"space", "Space", "%", 0.f, 100.f, 35.f, kFloat, false},
      {"dust", "Dust", "%", 0.f, 100.f, 15.f, kFloat, false},
      {"echo", "Echo", "%", 0.f, 100.f, 0.f, kFloat, false},
      {"mix", "Mix", "%", 0.f, 100.f, 100.f, kFloat, false},
      {"output", "Output", "dB", -18.f, 12.f, 0.f, kFloat, false},
      {"wow", "Wow", "%", 0.f, 100.f, 50.f, kFloat, false},
      {"flutter", "Flutter", "%", 0.f, 100.f, 35.f, kFloat, false},
      {"drive", "Drive", "%", 0.f, 100.f, 40.f, kFloat, false},
      {"tone", "Tone", "%", 0.f, 100.f, 60.f, kFloat, false},
      {"lowcut", "Low Cut", "Hz", 20.f, 500.f, 40.f, kFloat, true},
      {"crush", "Crush", "%", 0.f, 100.f, 0.f, kFloat, false},
      {"size", "Size", "%", 0.f, 100.f, 55.f, kFloat, false},
      {"decay", "Decay", "s", 0.4f, 16.f, 3.5f, kFloat, true},
      {"predelay", "Pre-delay", "ms", 0.f, 200.f, 25.f, kFloat, false},
      {"shimmer", "Shimmer", "%", 0.f, 100.f, 0.f, kFloat, false},
      {"duck", "Duck", "%", 0.f, 100.f, 35.f, kFloat, false},
      {"echotime", "Echo Time", "", 0.f, 6.f, 3.f, kChoice, false},
      {"feedback", "Feedback", "%", 0.f, 90.f, 40.f, kFloat, false},
      {"width", "Width", "%", 0.f, 150.f, 110.f, kFloat, false},
      {"autogain", "Auto Gain", "", 0.f, 1.f, 1.f, kToggle, false},
      {"bypass", "Bypass", "", 0.f, 1.f, 0.f, kToggle, false},
  };
  return defs[i];
}

constexpr int kEchoChoices = 7;
inline const char* echoTimeName(int i) {
  static const char* n[kEchoChoices] = {"1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2"};
  return n[std::max(0, std::min(kEchoChoices - 1, i))];
}
inline float echoTimeBeats(int i) {
  static const float b[kEchoChoices] = {0.25f, 1.f / 3.f, 0.5f, 0.75f, 1.f, 1.5f, 2.f};
  return b[std::max(0, std::min(kEchoChoices - 1, i))];
}

struct Preset {
  const char* name;
  float v[kParamCount - 1];   // every parameter except Bypass, in ParamId order
};

constexpr int kPresetCount = 10;
inline const Preset& preset(int i) {
  //  haze space dust echo  mix out  wow flut drive tone lowcut crush size decay pre shim duck time fb  width auto
  static const Preset p[kPresetCount] = {
      {"First Light",    {40, 35, 15,  0, 100, 0, 50, 35, 40, 60,  40,  0,  55,  3.5f, 25,  0, 35, 3, 40, 110, 1}},
      {"Worn Cassette",  {75, 20, 30,  0, 100, 0, 80, 60, 55, 45,  60,  8,  40,  2.2f, 15,  0, 30, 3, 35, 100, 1}},
      {"Midnight Radio", {65, 25, 20, 10, 100, 0, 45, 40, 60, 25, 260, 30,  30,  1.6f, 10,  0, 25, 2, 30,  80, 1}},
      {"Slowed Dream",   {45, 65, 10, 25, 100, 0, 60, 25, 30, 50,  40,  0,  80,  7.0f, 40, 25, 50, 5, 45, 130, 1}},
      {"Cathedral Haze", {30, 90,  5,  0, 100, 0, 40, 20, 25, 55,  40,  0, 100, 13.0f, 60, 50, 45, 4, 30, 140, 1}},
      {"Dusty Vinyl",    {35, 15, 65,  0, 100, 0, 35, 30, 35, 55,  50,  0,  35,  1.8f, 10,  0, 20, 3, 30, 100, 1}},
      {"Tape Echo",      {50, 25, 15, 60, 100, 0, 55, 45, 45, 50,  80,  0,  45,  2.5f, 20,  0, 40, 3, 60, 120, 1}},
      {"Broken Sampler", {55, 20, 20,  0, 100, 0, 30, 20, 50, 45,  60, 70,  40,  1.8f, 10,  0, 25, 2, 30,  90, 1}},
      {"Clean Air",      { 0, 45,  0, 15, 100, 0,  0,  0,  0, 85,  20,  0,  70,  4.5f, 30, 30, 40, 5, 35, 130, 1}},
      {"Init",           { 0,  0,  0,  0, 100, 0, 50, 35, 40, 60,  40,  0,  55,  3.5f, 25,  0, 35, 3, 40, 100, 1}},
  };
  return p[std::max(0, std::min(kPresetCount - 1, i))];
}

class Engine {
 public:
  // Written by the audio thread, read by the panel.
  struct Meters {
    std::atomic<float> inLevel{0.f}, outLevel{0.f}, low{0.f}, mid{0.f}, high{0.f};
    std::atomic<float> duck{1.f}, wowPhase{0.f}, wowDepth{0.f}, dust{0.f}, echo{0.f}, verb{0.f}, autoGain{1.f};
  };
  Meters meters;

  // Mono output for the panel spectrum. The audio thread writes, the panel copies the last kScopeSize samples;
  // a torn read only costs one slightly wrong frame on screen.
  static constexpr uint32_t kScopeSize = 2048;
  float scope[kScopeSize] = {};
  std::atomic<uint32_t> scopePos{0};
  float sampleRate() const { return fs; }

  Engine() {
    for (int i = 0; i < kParamCount; ++i) target[i] = paramDef(i).def;
  }

  void setParam(int i, float v) {
    if (i < 0 || i >= kParamCount) return;
    const ParamDef& d = paramDef(i);
    target[i] = clampf(v, d.min, d.max);
  }
  float param(int i) const { return (i >= 0 && i < kParamCount) ? target[i] : 0.f; }
  void loadPreset(int i) {
    const Preset& p = preset(i);
    for (int k = 0; k < kParamCount - 1; ++k) setParam(k, p.v[k]);
  }
  uint32_t latency() const { return (uint32_t)lat; }

  void prepare(double sampleRate) {
    fs = (float)sampleRate;
    lat = (int)std::lround(0.006 * sampleRate);   // centre of the wow delay; the dry path waits the same
    for (int c = 0; c < 2; ++c) {
      dry[c].init(lat + 4);
      tape[c].init(2 * lat + 16);
      dcb[c].prepare(fs);
      dust[c].prepare(fs, 0xA5A5u + 7919u * (uint32_t)c);
      bump[c].set(95.f, 0.9f, fs);
      sendHp[c].set(180.f, 0.6f, fs);
    }
    wf.prepare(fs);
    verb.prepare(fs);
    echo.prepare(fs, 3.f);
    agHpIn.set(110.f, 0.7f, fs);
    agHpOut.set(110.f, 0.7f, fs);
    splitLo.set(220.f, 0.7f, fs);
    splitHi.set(3200.f, 0.7f, fs);
    scAtt = std::exp(-1.f / (0.002f * fs));
    scRel = std::exp(-1.f / (0.14f * fs));
    slowA = 1.f - std::exp(-1.f / (1.2f * fs));
    agA = 1.f - std::exp(-1.f / (0.9f * fs));
    reset();
  }

  void reset() {
    for (int c = 0; c < 2; ++c) {
      dry[c].clear(); tape[c].clear(); sat[c].reset(); hp[c].reset(); lp[c].reset(); bump[c].reset();
      dustLp[c].reset(); crush[c].reset(); crushLp[c].reset(); dcb[c].reset(); dust[c].reset(); sendHp[c].reset();
    }
    verb.reset();
    echo.reset();
    agHpIn.reset(); agHpOut.reset(); splitLo.reset(); splitHi.reset();
    for (int i = 0; i < kParamCount; ++i) sm[i] = target[i];
    scEnv = 0.f; scSlow = 0.f; scAvg = 0.f; silentRun = 0; duckG = 1.f; agIn = agOut = 0.f; agGain = 1.f;
    silentFor = 0.f; dustGate = 1.f;
    byp = target[kBypass] > 0.5f ? 1.f : 0.f;
    for (Ramp* r : {&rMix, &rOut, &rRevSend, &rEchoSend, &rEchoVerb, &rSat, &rBump, &rDust, &rWowL, &rWowR, &rAg, &rDuck})
      r->jump(0.f);
    first = true;
    eIn = eOut = eLo = eMid = eHi = 0.f;
  }

  // Interleaving-safe: each output sample is written after its input sample has been read.
  void process(const float* inL, const float* inR, float* outL, float* outR, uint32_t n, double bpm) {
#ifdef YH_HAS_SSE
    const unsigned csr = _mm_getcsr();
    _mm_setcsr(csr | 0x8040);   // flush denormals to zero
#endif
    if (!(bpm > 20.0 && bpm < 400.0)) bpm = lastBpm;
    lastBpm = bpm;
    for (uint32_t off = 0; off < n; off += kBlock) {
      const int m = (int)std::min<uint32_t>(kBlock, n - off);
      control(m, (float)bpm);
      run(inL + off, inR + off, outL + off, outR + off, m);
    }
    meters.inLevel.store(std::sqrt(eIn), std::memory_order_relaxed);
    meters.outLevel.store(std::sqrt(eOut), std::memory_order_relaxed);
    meters.low.store(std::sqrt(eLo), std::memory_order_relaxed);
    meters.mid.store(std::sqrt(eMid), std::memory_order_relaxed);
    meters.high.store(std::sqrt(eHi), std::memory_order_relaxed);
    meters.duck.store(duckG, std::memory_order_relaxed);
    meters.wowPhase.store(wf.phase, std::memory_order_relaxed);
    meters.verb.store(std::sqrt(verb.level()), std::memory_order_relaxed);
    meters.echo.store(std::sqrt(echo.level()), std::memory_order_relaxed);
    meters.autoGain.store(agGain, std::memory_order_relaxed);
    meters.dust.store(dustEvents, std::memory_order_relaxed);
#ifdef YH_HAS_SSE
    _mm_setcsr(csr);
#endif
  }

 private:
  static constexpr int kBlock = 32;

  void control(int m, float bpm) {
    const float a = first ? 1.f : 1.f - std::exp(-(float)m / (0.04f * fs));
    for (int i = 0; i < kParamCount; ++i) {
      if (i == kEchoTime || i == kAutoGain || i == kBypass) sm[i] = target[i];
      else sm[i] += (target[i] - sm[i]) * a;
    }
    const float dt = (float)m / fs;
    const float h = sm[kHaze] * 0.01f, s = sm[kSpace] * 0.01f, d = sm[kDust] * 0.01f, e = sm[kEcho] * 0.01f;

    // Haze: the macro scales every tape and age control.
    const float wowAmt = sm[kWow] * 0.01f * std::pow(h, 1.2f);
    const float flutAmt = sm[kFlutter] * 0.01f * h;
    const float driveAmt = sm[kDrive] * 0.01f * h;
    float offL, offR;
    wf.tick(dt, wowAmt * 0.0045f * fs, flutAmt * 0.00009f * fs, offL, offR);
    offL = clampf(offL, 1.f - (float)lat, (float)lat - 2.f);
    offR = clampf(offR, 1.f - (float)lat, (float)lat - 2.f);
    if (first) { rWowL.jump(offL); rWowR.jump(offR); }
    rWowL.to(offL, m);
    rWowR.to(offR, m);
    meters.wowDepth.store(wowAmt + flutAmt * 0.3f, std::memory_order_relaxed);

    const float pre = 0.25f * dbToGain(driveAmt * 22.f);
    satPre = pre;
    satPost = 1.f / pre;
    satBias = driveAmt * 0.3f;
    satOff = std::tanh(satBias);
    rSat.to(std::min(1.f, driveAmt * 25.f), m);

    const float ht = std::pow(h, 0.7f);
    const float open = fs * 0.49f;
    const float toneHz = logLerp(1200.f, 18000.f, sm[kTone] * 0.01f);
    const float lpHz = logLerp(open, std::min(open, toneHz), ht);
    const float hpHz = logLerp(2.f, sm[kLowCut], ht);
    for (int c = 0; c < 2; ++c) {
      lp[c].set(lpHz, 0.75f, fs);
      hp[c].set(hpHz, 0.7f, fs);
      dustLp[c].set(lpHz, 0.7f, fs);
    }
    rBump.to(0.4f * h, m);

    const float cr = sm[kCrush] * 0.01f * std::pow(h, 1.3f);
    crushOn = cr > 0.002f;
    if (crushOn) {
      const float rate = logLerp(fs, 3500.f, std::pow(cr, 0.8f));
      crushRatio = std::min(1.f, rate / fs);
      const float bits = 24.f - 19.f * std::pow(cr, 1.2f);
      crushStep = std::pow(2.f, 1.f - bits);
      for (int c = 0; c < 2; ++c) crushLp[c].set(std::min(rate * 0.45f, fs * 0.45f), 0.7f, fs);
    }

    // Dust: density, loudness and hiss. Fades out after a second of silence so exports end clean.
    clickProb = (3.f + 140.f * std::pow(d, 1.4f)) / fs * (d > 0.f ? 1.f : 0.f);
    popProb = 1.4f * d * d / fs;
    dustAmp = 0.55f * std::pow(d, 0.8f);
    hissAmp = 0.010f * std::pow(d, 1.5f);
    silentFor = (float)silentRun / fs;
    const float gateT = silentFor > 1.f ? 0.f : 1.f;
    dustGate += (gateT - dustGate) * (gateT > dustGate ? std::min(1.f, dt / 0.02f) : std::min(1.f, dt / 0.6f));
    rDust.to(dustGate, m);
    dustEvents *= std::exp(-dt / 0.12f);

    // Space and echo.
    const float scale = logLerp(0.35f, 1.6f, sm[kSize] * 0.01f);
    const float decay = sm[kDecay] * (0.6f + 0.4f * s);
    const float dampHz = logLerp(2500.f, 14000.f, sm[kTone] * 0.01f);
    verb.control(m, scale, decay, dampHz, sm[kPreDelay], sm[kShimmer] * 0.01f * s);
    rRevSend.to(std::pow(s, 1.15f), m);
    const float beats = echoTimeBeats((int)std::lround(sm[kEchoTime]));
    echo.control(beats * 60.f / bpm * fs, sm[kFeedback] * 0.01f * (0.55f + 0.45f * e), dt);
    rEchoSend.to(e, m);
    rEchoVerb.to(0.35f * s, m);
    width = sm[kWidth] * 0.01f;

    // Duck the tails while the music hits, let them bloom in between.
    const float x = scEnv / (scAvg + 1e-5f);
    const float dTarget = 1.f - sm[kDuck] * 0.01f * 0.8f * smoothstepf(0.95f, 1.6f, x);
    duckG += (dTarget - duckG) * (dTarget < duckG ? std::min(1.f, dt / 0.006f) : std::min(1.f, dt / 0.28f));
    rDuck.to(duckG, m);

    // Auto gain: match the haze path to the input loudness, so the knob is judged by character, not by volume.
    float agT = 1.f;
    if (sm[kAutoGain] > 0.5f && agIn > 1e-7f) agT = clampf(std::sqrt(agIn / (agOut + 1e-12f)), 0.35f, 2.2f);
    if (sm[kAutoGain] > 0.5f && agIn <= 1e-7f) agT = agGain;
    agGain += (agT - agGain) * std::min(1.f, dt / 0.3f);
    rAg.to(agGain, m);

    rMix.to(sm[kMix] * 0.01f, m);
    rOut.to(dbToGain(sm[kOutput]), m);
    bypT = sm[kBypass] > 0.5f ? 1.f : 0.f;
    bypStep = (float)1.f / (0.02f * fs);
    if (first) {
      for (Ramp* r : {&rMix, &rOut, &rRevSend, &rEchoSend, &rEchoVerb, &rSat, &rBump, &rDust, &rAg, &rDuck}) r->jump(r->cur + r->step * (float)m);
      first = false;
    }
  }

  void run(const float* inL, const float* inR, float* outL, float* outR, int m) {
    const float eA = 1.f - std::exp(-1.f / (0.05f * fs));
    int events = 0;
    for (int k = 0; k < m; ++k) {
      const float xl = inL[k], xr = inR[k];
      dry[0].push(xl);
      dry[1].push(xr);
      const float dl = dry[0].tap(lat), dr = dry[1].tap(lat);

      const float lev = std::max(std::fabs(xl), std::fabs(xr));
      scEnv = lev + (lev > scEnv ? scAtt : scRel) * (scEnv - lev);
      scSlow += slowA * (lev * lev - scSlow);
      scAvg += slowA * (scEnv - scAvg);
      silentRun = lev > 3e-5f ? 0 : silentRun + 1;

      const float wl = rWowL.next(), wr = rWowR.next();
      const float satMix = rSat.next(), bumpAmt = rBump.next(), dustG = rDust.next(), ag = rAg.next();
      float mus[2];
      const float x2[2] = {xl, xr};
      const float off[2] = {wl, wr};
      for (int c = 0; c < 2; ++c) {
        tape[c].push(x2[c]);
        float v = tape[c].read((float)lat + off[c]);
        if (satMix > 0.f) {
          const float st = sat[c].process(v * satPre, satBias, satOff) * satPost;
          v += (st - v) * satMix;
        }
        v = hp[c].tick(v).hp;
        v += bumpAmt * bump[c].tick(v).bp;
        v = lp[c].tick(v).lp;
        if (crushOn) v = crushLp[c].tick(crush[c].process(v, crushRatio, crushStep)).lp;
        mus[c] = dcb[c].process(v);
      }

      // Loudness detectors for auto gain (mono, low end ignored).
      const float mi = agHpIn.tick(0.5f * (dl + dr)).hp, mo = agHpOut.tick(0.5f * (mus[0] + mus[1])).hp;
      agIn += agA * (mi * mi - agIn);
      agOut += agA * (mo * mo - agOut);
      mus[0] *= ag;
      mus[1] *= ag;

      float dust2[2] = {0.f, 0.f};
      if (clickProb > 0.f && dustG > 0.0001f)
        for (int c = 0; c < 2; ++c) dust2[c] = dustLp[c].tick(dust[c].tick(clickProb, popProb, dustAmp, hissAmp, events)).lp * dustG;

      // Space: echo and reverb on the haze signal, low end kept out so the bass stays tight.
      const float sL = sendHp[0].tick(mus[0]).hp, sR = sendHp[1].tick(mus[1]).hp;
      float eL, eR, rL, rR;
      echo.tick(0.5f * (sL + sR) * rEchoSend.next(), eL, eR);
      const float rs = rRevSend.next(), ev = rEchoVerb.next();
      verb.tick(sL * rs + eL * ev, sR * rs + eR * ev, rL, rR);
      const float g = rDuck.next();
      float spL = (rL + eL * 0.8f) * g, spR = (rR + eR * 0.8f) * g;
      const float mid = 0.5f * (spL + spR), side = 0.5f * (spL - spR) * width;
      spL = mid + side;
      spR = mid - side;

      const float wetL = softClip(mus[0] + dust2[0] + spL), wetR = softClip(mus[1] + dust2[1] + spR);
      const float mix = rMix.next(), og = rOut.next();
      float yl = (dl + (wetL - dl) * mix) * og, yr = (dr + (wetR - dr) * mix) * og;
      if (byp != bypT) byp = bypT > byp ? std::min(bypT, byp + bypStep) : std::max(bypT, byp - bypStep);
      if (byp > 0.f) { yl += (dl - yl) * byp; yr += (dr - yr) * byp; }
      outL[k] = yl;
      outR[k] = yr;

      // Panel meters.
      const float mo2 = 0.5f * (yl + yr);
      scope[scopeW] = mo2;
      scopeW = (scopeW + 1) & (kScopeSize - 1);
      const Svf::Out lo = splitLo.tick(mo2), hi = splitHi.tick(mo2);
      eIn += eA * (0.5f * (xl * xl + xr * xr) - eIn);
      eOut += eA * (0.5f * (yl * yl + yr * yr) - eOut);
      eLo += eA * (lo.lp * lo.lp - eLo);
      eHi += eA * (hi.hp * hi.hp - eHi);
      const float md = mo2 - lo.lp - hi.hp;
      eMid += eA * (md * md - eMid);
    }
    dustEvents += (float)events;
    scopePos.store(scopeW, std::memory_order_release);
  }

  uint32_t scopeW = 0;

  float fs = 48000.f;
  int lat = 288;
  float target[kParamCount] = {}, sm[kParamCount] = {};
  bool first = true;
  double lastBpm = 120.0;

  DelayLine dry[2], tape[2];
  WowFlutter wf;
  Saturator sat[2];
  Svf hp[2], lp[2], bump[2], dustLp[2], crushLp[2], sendHp[2];
  Crusher crush[2];
  DcBlock dcb[2];
  Dust dust[2];
  Reverb verb;
  Echo echo;
  Svf agHpIn, agHpOut, splitLo, splitHi;

  Ramp rMix, rOut, rRevSend, rEchoSend, rEchoVerb, rSat, rBump, rDust, rWowL, rWowR, rAg, rDuck;
  float satPre = 0.25f, satPost = 4.f, satBias = 0.f, satOff = 0.f;
  bool crushOn = false;
  float crushRatio = 1.f, crushStep = 0.f;
  float clickProb = 0.f, popProb = 0.f, dustAmp = 0.f, hissAmp = 0.f, silentFor = 0.f, dustGate = 1.f, dustEvents = 0.f;
  float width = 1.f;
  int silentRun = 0;
  float scAvg = 0.f;
  float scEnv = 0.f, scSlow = 0.f, scAtt = 0.f, scRel = 0.f, slowA = 0.f, duckG = 1.f;
  float agIn = 0.f, agOut = 0.f, agA = 0.f, agGain = 1.f;
  float byp = 0.f, bypT = 0.f, bypStep = 0.001f;
  float eIn = 0.f, eOut = 0.f, eLo = 0.f, eMid = 0.f, eHi = 0.f;
};

}  // namespace yh
