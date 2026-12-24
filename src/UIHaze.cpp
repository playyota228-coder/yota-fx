// Yota Haze panel: NanoVG drawing after mock/index.html (960 x 600 logical units), the pad background is a
// GLSL shader drawn with raw GL before NanoVG flushes (see ui/PadShader.hpp).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "DistrhoUI.hpp"
#include "PluginHaze.hpp"
#include "ui/Fonts.hpp"
#include "ui/PadShader.hpp"
#include "ui/Spectrum.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

START_NAMESPACE_DISTRHO

using DGL_NAMESPACE::Color;
using DGL_NAMESPACE::Rectangle;

namespace {

constexpr float kPi = 3.14159265f;

// Layout (logical units, same as the mock).
constexpr float kPadX = 24.f, kPadY = 70.f, kPadW = 600.f, kPadH = 446.f, kPadR = 18.f;
constexpr float kPillX = 358.f, kPillY = 16.f, kPillW = 300.f, kPillH = 36.f;
constexpr float kPwrX = 919.f, kPwrY = 34.f, kPwrR = 17.f;
constexpr float kMenuX = 358.f, kMenuY = 58.f, kMenuW = 300.f, kMenuRow = 28.f, kMenuPad = 8.f;
constexpr float kAutoX = 836.f, kAutoY = 540.f, kAutoW = 100.f, kAutoH = 28.f;

const Color cBg(13, 11, 22), cPanel(21, 18, 31), cTxt(239, 232, 255), cDim(139, 130, 166);
const Color cA1(255, 179, 138), cA2(255, 111, 163), cA3(156, 123, 255);
const Color cLine(255, 255, 255, 0.07f);

Color mixc(const Color& a, const Color& b, float u) { return Color(a, b, std::max(0.f, std::min(1.f, u))); }

// The accent gradient of the knobs: violet, pink, peach.
Color grad3(float t) {
  t = std::max(0.f, std::min(1.f, t));
  return t < 0.55f ? mixc(cA3, cA2, t / 0.55f) : mixc(cA2, cA1, (t - 0.55f) / 0.45f);
}

struct KnobDef {
  int param;
  float x, y;
  bool big, tweak;
  const char* label;
};

constexpr float tcol(int i) { return 46.f + 92.6667f * ((float)i + 0.5f); }

const KnobDef kKnobs[] = {
    {yh::kDust, 713.5f, 290.f, true, false, "DUST"},
    {yh::kEcho, 866.5f, 290.f, true, false, "ECHO"},
    {yh::kMix, 713.5f, 446.f, true, false, "MIX"},
    {yh::kOutput, 866.5f, 446.f, true, false, "OUTPUT"},
    {yh::kWow, tcol(0), 139.f, false, true, "WOW"},
    {yh::kFlutter, tcol(1), 139.f, false, true, "FLUTTER"},
    {yh::kDrive, tcol(2), 139.f, false, true, "DRIVE"},
    {yh::kTone, tcol(3), 139.f, false, true, "TONE"},
    {yh::kLowCut, tcol(4), 139.f, false, true, "LOW CUT"},
    {yh::kCrush, tcol(5), 139.f, false, true, "CRUSH"},
    {yh::kSize, tcol(0), 268.f, false, true, "SIZE"},
    {yh::kDecay, tcol(1), 268.f, false, true, "DECAY"},
    {yh::kPreDelay, tcol(2), 268.f, false, true, "PRE-DELAY"},
    {yh::kShimmer, tcol(3), 268.f, false, true, "SHIMMER"},
    {yh::kDuck, tcol(4), 268.f, false, true, "DUCK"},
    {yh::kWidth, tcol(5), 268.f, false, true, "WIDTH"},
    {yh::kFeedback, 365.f, 398.f, false, true, "FEEDBACK"},
};
constexpr int kKnobCount = (int)(sizeof(kKnobs) / sizeof(kKnobs[0]));

// Hit targets besides knobs (knobs hit as their parameter index).
enum Hit : int {
  hNone = -1, hPad = 100, hPrev, hNext, hName, hTweak, hPower, hAuto, hMenuOut, hSeg = 200, hMenu = 300
};

float norm01(int i, float v) {
  const yh::ParamDef& d = yh::paramDef(i);
  float t = d.logScale ? std::log(std::max(v, d.min) / d.min) / std::log(d.max / d.min) : (v - d.min) / (d.max - d.min);
  return std::max(0.f, std::min(1.f, t));
}
float denorm(int i, float t) {
  const yh::ParamDef& d = yh::paramDef(i);
  t = std::max(0.f, std::min(1.f, t));
  return d.logScale ? d.min * std::pow(d.max / d.min, t) : d.min + (d.max - d.min) * t;
}

// Value text under a knob. precise: one more decimal (while hovered or dragged).
void formatValue(int i, float v, bool precise, char* out, size_t n) {
  switch (i) {
    case yh::kOutput: {
      const float r = precise ? std::round(v * 100.f) / 100.f : std::round(v * 10.f) / 10.f;
      if (std::fabs(r) < 0.005f) std::snprintf(out, n, precise ? "0.00 dB" : "0.0 dB");
      else std::snprintf(out, n, precise ? "%+.2f dB" : "%+.1f dB", r);
      return;
    }
    case yh::kTone: {
      const float hz = 1200.f * std::pow(15.f, v * 0.01f);
      std::snprintf(out, n, precise ? "%.2f kHz" : "%.1f kHz", hz * 0.001f);
      return;
    }
    case yh::kLowCut: std::snprintf(out, n, precise ? "%.1f Hz" : "%.0f Hz", v); return;
    case yh::kDecay: std::snprintf(out, n, precise ? "%.2f s" : "%.1f s", v); return;
    case yh::kPreDelay: std::snprintf(out, n, precise ? "%.1f ms" : "%.0f ms", v); return;
    case yh::kDust: case yh::kEcho: case yh::kCrush: case yh::kShimmer: case yh::kDuck:
      if (v < 0.05f) { std::snprintf(out, n, "OFF"); return; }
      break;
    default: break;
  }
  std::snprintf(out, n, precise ? "%.1f%%" : "%.0f%%", v);
}

double nowSeconds() {
  using namespace std::chrono;
  static const steady_clock::time_point t0 = steady_clock::now();
  return duration<double>(steady_clock::now() - t0).count();
}

}  // namespace

class UIHaze : public UI {
 public:
  UIHaze() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT, true) {
    fMan6 = createFontFromMemory("manrope600", manrope600_data, manrope600_size, false);
    fMan8 = createFontFromMemory("manrope800", manrope800_data, manrope800_size, false);
    fUnb3 = createFontFromMemory("unbounded300", unbounded300_data, unbounded300_size, false);
    fUnb7 = createFontFromMemory("unbounded700", unbounded700_data, unbounded700_size, false);

    for (int i = 0; i < yh::kParamCount; ++i) vals[i] = yh::paramDef(i).def;
    if (PluginHaze* p = plugin()) {
      for (int i = 0; i < yh::kParamCount; ++i) vals[i] = p->engine.param(i);
      presetIdx = std::max(0, std::min(yh::kPresetCount - 1, p->currentPreset.load()));
      lastDust = p->engine.meters.dust.load(std::memory_order_relaxed);
    }
    for (int i = 0; i < yh::kParamCount; ++i) disp[i] = vals[i];
    byAmt = vals[yh::kBypass] > 0.5f ? 1.f : 0.f;

    // Debug switches for screenshots (harmless in normal use).
    if (const char* e = std::getenv("YH_UI_TWEAK")) tweak = e[0] == '1';
    if (const char* e = std::getenv("YH_UI_MENU")) menuOpen = e[0] == '1';
    if (const char* e = std::getenv("YH_UI_SCALE")) {
      const double s = std::atof(e);
      if (s > 1.0 && s <= 3.0) setSize((uint)(DISTRHO_UI_DEFAULT_WIDTH * s), (uint)(DISTRHO_UI_DEFAULT_HEIGHT * s));
    }
    lastT = nowSeconds();
  }

 protected:
  // ---------------------------------------------------------------------------------------------- host side

  void parameterChanged(uint32_t index, float value) override {
    if (index >= (uint32_t)yh::kParamCount) return;
    vals[index] = value;   // disp[] eases toward it in animate()
  }

  void programLoaded(uint32_t index) override {
    presetIdx = std::max(0, std::min(yh::kPresetCount - 1, (int)index));
    repaint();
  }

  void stateChanged(const char* key, const char* value) override {
    if (key != nullptr && value != nullptr && std::strcmp(key, "preset") == 0) {
      const int i = std::atoi(value);
      if (i >= 0 && i < yh::kPresetCount) presetIdx = i;
    }
  }

  void uiIdle() override {
    // 60 Hz while the user works with the panel, 30 Hz otherwise (shared PC).
    ++idleTick;
    const bool busy = drag != kDragNone || menuOpen || nowSeconds() - lastInput < 1.0;
    if (busy || (idleTick & 1)) repaint();
  }

  // ---------------------------------------------------------------------------------------------- drawing

  // Own frame setup: NanoVG gets the physical/logical ratio so text and edges stay sharp when scaled up.
  void onDisplay() override {
    const uint w = getWidth(), h = getHeight();
    const uint pw = getWindow().getWidth();
    const float ratio = (w > 0 && pw > 0) ? (float)pw / (float)w : 1.f;
    NanoVG::beginFrame(w, h, ratio > 0.1f ? ratio : 1.f);
    onNanoDisplay();
    NanoVG::endFrame();
  }

  void onNanoDisplay() override {
    const double tn = nowSeconds();
    const float dt = (float)std::max(0.0, std::min(0.1, tn - lastT));
    lastT = tn;
    animate(dt);

    drawPadShader((float)tn);
    drawBackground();
    drawPad((float)tn);
    if (tweak) drawTweakPage();
    drawSide();
    drawFooter();
    drawHeader();
    if (byAmt > 0.001f) {
      beginPath();
      rect(0, 0, 960, 600);
      fillColor(Color(8, 6, 14, 0.42f * byAmt));
      fill();
    }
    drawPower();
    if (menuOpen) drawMenu();
  }

 private:
  // ---------------------------------------------------------------------------------------------- state

  PluginHaze* plugin() const { return static_cast<PluginHaze*>(getPluginInstancePointer()); }

  FontId fMan6 = -1, fMan8 = -1, fUnb3 = -1, fUnb7 = -1;
  float vals[yh::kParamCount] = {}, disp[yh::kParamCount] = {}, hot[yh::kParamCount] = {};
  int presetIdx = 0;
  bool tweak = false, menuOpen = false;
  int hover = hNone, menuHover = -1;

  enum Drag { kDragNone, kDragKnob, kDragPad } drag = kDragNone;
  int dragParam = -1;
  float dragNorm = 0.f, lastMX = 0.f, lastMY = 0.f, padUX = 0.f, padUY = 0.f;
  int lastClickHit = hNone;
  uint lastClickTime = 0;
  double lastInput = -10.0, lastT = 0.0;
  unsigned idleTick = 0;

  // animation
  float byAmt = 0.f, reelL = 0.4f, reelR = 0.7f, reelRun = 1.f, mIn = 0.f, mOut = 0.f, lvl = 0.f, lastDust = 0.f;
  struct Spark { float x, y, life, size; };
  Spark sparks[24] = {};
  yhui::Spectrum spec;
  yhui::PadShader pad;
  struct SegRect { float x, y, w, h; };
  SegRect segs[yh::kEchoChoices] = {};
  unsigned seed = 12345u;

  float frand() {
    seed = seed * 1664525u + 1013904223u;
    return (float)(seed >> 8) / 16777216.f;
  }

  void animate(float dt) {
    // Ease displayed values toward the real ones (presets glide, drags stay direct).
    const float a = std::min(1.f, dt * 16.f);
    for (int i = 0; i < yh::kParamCount; ++i) {
      const bool live = (drag == kDragKnob && dragParam == i) || (drag == kDragPad && (i == yh::kHaze || i == yh::kSpace));
      disp[i] = live ? vals[i] : disp[i] + (vals[i] - disp[i]) * a;
      const bool h = hover == i || (drag == kDragKnob && dragParam == i);
      hot[i] += ((h ? 1.f : 0.f) - hot[i]) * std::min(1.f, dt * 12.f);
    }
    const float by = vals[yh::kBypass] > 0.5f ? 1.f : 0.f;
    byAmt += (by - byAmt) * std::min(1.f, dt * 8.f);

    PluginHaze* p = plugin();
    float wowPh = 0.f, wowDepth = 0.f, inL = 0.f, outL = 0.f, dust = 0.f;
    if (p) {
      const auto& m = p->engine.meters;
      wowPh = m.wowPhase.load(std::memory_order_relaxed);
      wowDepth = m.wowDepth.load(std::memory_order_relaxed);
      inL = m.inLevel.load(std::memory_order_relaxed);
      outL = m.outLevel.load(std::memory_order_relaxed);
      dust = m.dust.load(std::memory_order_relaxed);
      spec.update(p->engine.scope, p->engine.scopePos.load(std::memory_order_acquire), p->engine.sampleRate(), dt);
    }

    // Reels: steady speed with the wow cycle on top; they spin down when bypassed.
    reelRun += ((by > 0.5f ? 0.f : 1.f) - reelRun) * std::min(1.f, dt * 2.5f);
    const float wob = 1.f + 0.9f * std::min(1.f, wowDepth * 1.6f) * std::sin(2.f * kPi * wowPh);
    reelL = std::fmod(reelL + dt * 1.3f * wob * reelRun, 2.f * kPi);
    reelR = std::fmod(reelR + dt * 1.7f * wob * reelRun, 2.f * kPi);

    // Meters: dB scale, instant rise, smooth fall.
    auto meter = [dt](float& v, float lin) {
      const float db = 20.f * std::log10(std::max(lin, 1e-6f));
      const float t = std::max(0.f, std::min(1.f, (db + 48.f) / 48.f));
      v = t > v ? v + (t - v) * std::min(1.f, dt * 30.f) : std::max(t, v - dt * 0.8f);
    };
    meter(mIn, inL);
    meter(mOut, outL);
    lvl += (std::min(1.f, outL * 3.f) - lvl) * std::min(1.f, dt * 6.f);

    // Crackle sparks: the engine's dust counter is a leaky event count, new events = rise above the decay.
    const float fresh = dust - lastDust * std::exp(-dt / 0.12f);
    lastDust = dust;
    int spawn = fresh > 0.5f ? std::min(3, (int)(fresh + 0.5f)) : 0;
    for (auto& s : sparks) {
      if (s.life > 0.f) s.life -= dt;
      else if (spawn > 0) {
        s.x = kPadX + 30.f + frand() * (kPadW - 60.f);
        s.y = kPadY + 30.f + frand() * (kPadH - 60.f);
        s.life = 0.22f + 0.15f * frand();
        s.size = 0.6f + frand() * 0.8f;
        --spawn;
      }
    }
  }

  // ---------------------------------------------------------------------------------------------- text helpers

  // NanoVG sizes text by ascender minus descender, CSS by the em: hhea (asc - desc) / unitsPerEm.
  float emScale(FontId f) const { return (f == fUnb3 || f == fUnb7) ? 1.24f : 1.366f; }

  float label(float x, float y, const char* s, FontId f, float size, float spacingEm, const Color& c, int align) {
    fontFaceId(f);
    fontSize(size * emScale(f));
    textLetterSpacing(size * spacingEm);
    textAlign(align);
    fillColor(c);
    return text(x, y, s, nullptr);
  }
  float textWidth(const char* s, FontId f, float size, float spacingEm) {
    fontFaceId(f);
    fontSize(size * emScale(f));
    textLetterSpacing(size * spacingEm);
    textAlign(ALIGN_LEFT | ALIGN_MIDDLE);
    Rectangle<float> b;
    return textBounds(0, 0, s, nullptr, b);
  }

  // ---------------------------------------------------------------------------------------------- pieces

  void drawPadShader(float t) {
    const uint w = getWidth(), h = getHeight();
    const float pw = (float)getWindow().getWidth(), ph = (float)getWindow().getHeight();
    if (w == 0 || h == 0) return;
    const float sx = pw / (float)w, sy = ph / (float)h;
    // One pixel of margin: the background drawn on top with a rounded hole covers it.
    const int x0 = (int)std::floor(kPadX * sx) - 1, x1 = (int)std::ceil((kPadX + kPadW) * sx) + 1;
    const int yTop = (int)std::floor(kPadY * sy) - 1, yBot = (int)std::ceil((kPadY + kPadH) * sy) + 1;
    const yhui::PadShader::Uniforms u{t + 12.3f, disp[yh::kHaze] * 0.01f, disp[yh::kSpace] * 0.01f, byAmt, lvl};
    padOk = pad.draw(x0, (int)ph - yBot, x1 - x0, yBot - yTop, 0.5f * (sx + sy), u);
  }
  bool padOk = false;

  void drawBackground() {
    if (!padOk) {   // shader not available: a plain dusk gradient keeps the pad alive
      beginPath();
      roundedRect(kPadX, kPadY, kPadW, kPadH, kPadR);
      fillPaint(linearGradient(0, kPadY, 0, kPadY + kPadH, Color(14, 11, 32), Color(255, 150, 120)));
      fill();
      beginPath();
      rect(kPadX, kPadY + kPadH * 0.7f, kPadW, kPadH * 0.3f);
      fillColor(Color(30, 18, 40));
      fill();
    }
    // Panel background with a rounded hole over the pad, so the shader shows through with clean corners.
    beginPath();
    rect(-2, -2, 964, 604);
    roundedRect(kPadX, kPadY, kPadW, kPadH, kPadR);
    pathWinding(NanoVG::CW);
    save();   // elliptical gradient: the paint takes the transform, the path is already built
    translate(288.f, 0.f);
    scale(1.f, 540.f / 1152.f);
    fillPaint(radialGradient(0, 0, 0, 0.6f * 1152.f, Color(26, 21, 48), cBg));
    fill();
    restore();
    // Pad drop shadow, outside the pad only.
    beginPath();
    rect(kPadX - 70, kPadY - 50, kPadW + 140, kPadH + 150);
    roundedRect(kPadX, kPadY, kPadW, kPadH, kPadR);
    pathWinding(NanoVG::CW);
    fillPaint(boxGradient(kPadX, kPadY + 20.f, kPadW, kPadH, kPadR, 60.f, Color(0, 0, 0, 0.5f), Color(0, 0, 0, 0.f)));
    fill();
  }

  void drawArrowUp(float x, float y, const Color& c) {
    beginPath();
    moveTo(x, y + 4.f);
    lineTo(x, y - 4.f);
    moveTo(x - 3.f, y - 1.f);
    lineTo(x, y - 4.f);
    lineTo(x + 3.f, y - 1.f);
    strokeColor(c);
    strokeWidth(1.4f);
    lineCap(ROUND);
    lineJoin(ROUND);
    stroke();
  }
  void drawArrowRight(float x, float y, const Color& c) {
    beginPath();
    moveTo(x - 4.f, y);
    lineTo(x + 4.f, y);
    moveTo(x + 1.f, y - 3.f);
    lineTo(x + 4.f, y);
    lineTo(x + 1.f, y + 3.f);
    strokeColor(c);
    strokeWidth(1.4f);
    lineCap(ROUND);
    lineJoin(ROUND);
    stroke();
  }

  void padPos(float& x, float& y) const {
    x = kPadX + 30.f + disp[yh::kHaze] * 0.01f * 540.f;
    y = kPadY + 416.f - disp[yh::kSpace] * 0.01f * 386.f;
  }

  void drawPad(float t) {
    save();
    scissor(kPadX, kPadY, kPadW, kPadH);
    // Dot grid.
    beginPath();
    for (float gy = kPadY + 48.f; gy < kPadY + kPadH; gy += 50.f)
      for (float gx = kPadX + 50.f; gx < kPadX + kPadW; gx += 50.f) circle(gx, gy, 1.2f);
    fillColor(Color(255, 255, 255, 0.10f));
    fill();

    // Axis words.
    const Color ax(255, 240, 255, 0.55f);
    label(kPadX + 18.f, kPadY + kPadH - 20.f, "CLEAN", fMan8, 10.f, 0.22f, ax, ALIGN_LEFT | ALIGN_MIDDLE);
    label(kPadX + 18.f, kPadY + kPadH - 40.f, "DRY", fMan8, 10.f, 0.22f, Color(255, 240, 255, 0.33f), ALIGN_LEFT | ALIGN_MIDDLE);
    const float wt = textWidth("WORN TAPE", fMan8, 10.f, 0.22f);
    label(kPadX + kPadW - 32.f - wt, kPadY + kPadH - 20.f, "WORN TAPE", fMan8, 10.f, 0.22f, ax, ALIGN_LEFT | ALIGN_MIDDLE);
    drawArrowRight(kPadX + kPadW - 23.f, kPadY + kPadH - 20.f, ax);
    drawArrowUp(kPadX + 22.f, kPadY + 24.f, ax);
    label(kPadX + 32.f, kPadY + 24.f, "VAST SPACE", fMan8, 10.f, 0.22f, ax, ALIGN_LEFT | ALIGN_MIDDLE);

    float px, py;
    padPos(px, py);

    // Crosshair.
    beginPath();
    rect(px - 0.5f, kPadY, 1.f, kPadH);
    rect(kPadX, py - 0.5f, kPadW, 1.f);
    fillColor(Color(255, 220, 220, 0.18f));
    fill();

    // Dust sparks.
    for (const auto& s : sparks) {
      if (s.life <= 0.f) continue;
      const float k = std::min(1.f, s.life / 0.2f) * (1.f - byAmt);
      beginPath();
      circle(s.x, s.y, 4.5f * s.size);
      fillPaint(radialGradient(s.x, s.y, 0.f, 4.5f * s.size, Color(255, 225, 200, 0.4f * k), Color(255, 160, 140, 0.f)));
      fill();
      beginPath();
      circle(s.x, s.y, 1.1f * s.size);
      fillColor(Color(255, 245, 235, 0.95f * k));
      fill();
    }

    // Puck: halo, outer glows, inset glow, ring, core.
    const float pulse = 1.f + 0.06f * lvl + 0.02f * std::sin(t * 1.6f);
    const float gk = 1.f - 0.75f * byAmt;   // glows fade with bypass, like the desaturated scene
    beginPath();
    circle(px, py, 50.f * pulse);
    strokeColor(Color(255, 200, 190, 0.25f));
    strokeWidth(1.f);
    stroke();
    beginPath();
    circle(px, py, 28.f + 70.f);
    circle(px, py, 28.f);
    pathWinding(NanoVG::CW);
    fillPaint(radialGradient(px, py, 22.f, 28.f + 60.f, Color(255, 111, 163, 0.42f * gk), Color(255, 111, 163, 0.f)));
    fill();
    beginPath();
    circle(px, py, 28.f + 26.f);
    circle(px, py, 28.f);
    pathWinding(NanoVG::CW);
    fillPaint(radialGradient(px, py, 26.f, 28.f + 22.f, Color(255, 150, 140, 0.75f * gk), Color(255, 150, 140, 0.f)));
    fill();
    beginPath();
    circle(px, py, 28.f);
    fillPaint(radialGradient(px, py, 13.f, 28.f, Color(255, 180, 150, 0.f), Color(255, 180, 150, 0.5f * gk)));
    fill();
    beginPath();
    circle(px, py, 27.f);
    strokeColor(Color(255, 230, 210, 0.9f));
    strokeWidth(2.f);
    stroke();
    beginPath();
    circle(px, py, 18.f);
    fillPaint(radialGradient(px, py, 5.f, 18.f, Color(255, 255, 255, 0.7f), Color(255, 255, 255, 0.f)));
    fill();
    beginPath();
    circle(px, py, 6.f);
    fillColor(Color(255, 243, 234));
    fill();

    // Value chip; it flips to the left of the puck near the right edge.
    char hz[8], sp[8];
    std::snprintf(hz, sizeof(hz), "%d", (int)std::lround(vals[yh::kHaze]));
    std::snprintf(sp, sizeof(sp), "%d", (int)std::lround(vals[yh::kSpace]));
    const float fs = 11.f, ls = 0.08f;
    const float w1 = textWidth("HAZE ", fMan8, fs, ls), w2 = textWidth(hz, fMan8, fs, ls);
    const float w3 = textWidth("  \xC2\xB7  ", fMan8, fs, ls), w4 = textWidth("SPACE ", fMan8, fs, ls);
    const float w5 = textWidth(sp, fMan8, fs, ls);
    const float cw = w1 + w2 + w3 + w4 + w5 + 20.f, ch = 25.f;
    float cx = px + 38.f;
    if (cx + cw > kPadX + kPadW - 8.f) cx = px - 38.f - cw;
    float cy = py - 12.f;
    cy = std::max(kPadY + 8.f, std::min(kPadY + kPadH - 8.f - ch, cy));
    beginPath();
    roundedRect(cx, cy, cw, ch, 10.f);
    fillColor(Color(13, 11, 22, 0.6f));
    fill();
    strokeColor(Color(255, 255, 255, 0.1f));
    strokeWidth(1.f);
    stroke();
    float x = cx + 10.f;
    const float ty = cy + ch * 0.5f + 0.5f;
    x = label(x, ty, "HAZE ", fMan8, fs, ls, cTxt, ALIGN_LEFT | ALIGN_MIDDLE);
    x = label(x, ty, hz, fMan8, fs, ls, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
    x = label(x, ty, "  \xC2\xB7  ", fMan8, fs, ls, cTxt, ALIGN_LEFT | ALIGN_MIDDLE);
    x = label(x, ty, "SPACE ", fMan8, fs, ls, cTxt, ALIGN_LEFT | ALIGN_MIDDLE);
    label(x, ty, sp, fMan8, fs, ls, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
    restore();

    // Pad frame.
    beginPath();
    roundedRect(kPadX + 0.5f, kPadY + 0.5f, kPadW - 1.f, kPadH - 1.f, kPadR);
    strokeColor(cLine);
    strokeWidth(1.f);
    stroke();
  }

  void drawKnob(float cx, float cy, bool big, float v, float hv) {
    const float size = big ? 84.f : 58.f;
    const float c = size * 0.5f, r = c - (big ? 9.f : 6.f), w = big ? 5.f : 3.5f;
    const float a0 = 0.75f * kPi, a1 = 2.25f * kPi, av = a0 + (a1 - a0) * v;
    beginPath();
    arc(cx, cy, r, a0, a1, NanoVG::CW);
    strokeColor(Color(255, 255, 255, 0.08f));
    strokeWidth(w);
    lineCap(ROUND);
    stroke();
    if (v > 0.002f) {
      // Glow under the value arc.
      beginPath();
      arc(cx, cy, r, a0, av, NanoVG::CW);
      strokeColor(Color(255, 111, 163, 0.16f + 0.14f * hv));
      strokeWidth(w + 5.f);
      stroke();
      // SVG objectBoundingBox gradient (0,1) -> (1,0) over the arc's own bounds, drawn as short segments.
      float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
      const int n = std::max(2, (int)std::ceil((av - a0) / (6.f * kPi / 180.f)));
      for (int k = 0; k <= n; ++k) {
        const float a = a0 + (av - a0) * (float)k / (float)n;
        const float x = cx + r * std::cos(a), y = cy + r * std::sin(a);
        mnx = std::min(mnx, x); mxx = std::max(mxx, x); mny = std::min(mny, y); mxy = std::max(mxy, y);
      }
      for (float q = 0.5f * kPi; q < 4.f * kPi; q += 0.5f * kPi)   // extreme points inside the arc
        if (q > a0 && q < av) {
          const float x = cx + r * std::cos(q), y = cy + r * std::sin(q);
          mnx = std::min(mnx, x); mxx = std::max(mxx, x); mny = std::min(mny, y); mxy = std::max(mxy, y);
        }
      const float bw = std::max(1.f, mxx - mnx), bh = std::max(1.f, mxy - mny);
      auto colAt = [&](float a) {
        const float x = cx + r * std::cos(a), y = cy + r * std::sin(a);
        return grad3(((x - mnx) / bw + 1.f - (y - mny) / bh) * 0.5f);
      };
      lineCap(BUTT);
      strokeWidth(w);
      const float ov = 0.6f * kPi / 180.f;
      for (int k = 0; k < n; ++k) {
        const float s0 = a0 + (av - a0) * (float)k / (float)n, s1 = a0 + (av - a0) * (float)(k + 1) / (float)n;
        beginPath();
        arc(cx, cy, r, k == 0 ? s0 : s0 - ov, s1, NanoVG::CW);
        strokeColor(colAt(0.5f * (s0 + s1)));
        stroke();
      }
      // Round caps.
      beginPath();
      circle(cx + r * std::cos(a0), cy + r * std::sin(a0), w * 0.5f);
      fillColor(colAt(a0));
      fill();
      beginPath();
      circle(cx + r * std::cos(av), cy + r * std::sin(av), w * 0.5f);
      fillColor(colAt(av));
      fill();
      lineCap(ROUND);
    }
    const float rd = r - (big ? 10.f : 7.f);
    beginPath();
    circle(cx, cy, rd);
    fillPaint(radialGradient(cx - 0.2f * rd, cy - 0.4f * rd, 0.f, 1.6f * rd, mixc(Color(44, 38, 64), Color(58, 50, 82), hv * 0.6f), Color(20, 17, 29)));
    fill();
    strokeColor(Color(255, 255, 255, 0.07f + 0.05f * hv));
    strokeWidth(1.f);
    stroke();
    const float rr = r - (big ? 17.f : 11.f);
    beginPath();
    circle(cx + rr * std::cos(av), cy + rr * std::sin(av), big ? 3.6f : 2.6f);
    fillColor(Color(255, 241, 230));
    fill();
  }

  void drawKnobValue(const KnobDef& k, float cx, float y, float size) {
    const int i = k.param;
    const bool precise = drag == kDragKnob && dragParam == i;
    char buf[24];
    formatValue(i, vals[i], precise, buf, sizeof(buf));
    label(cx, y, buf, fMan8, size, 0.02f, mixc(cTxt, cA1, hot[i]), ALIGN_CENTER | ALIGN_MIDDLE);
  }

  void drawTweakPage() {
    beginPath();
    roundedRect(kPadX, kPadY, kPadW, kPadH, kPadR);
    fillColor(Color(15, 12, 24, 0.94f));
    fill();
    strokeColor(cLine);
    strokeWidth(1.f);
    stroke();
    const float hx = kPadX + 22.f;
    label(hx, 95.f, "TAPE", fMan8, 10.5f, 0.24f, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
    label(hx, 225.f, "SPACE", fMan8, 10.5f, 0.24f, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
    label(hx, 355.f, "ECHO", fMan8, 10.5f, 0.24f, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
    for (const KnobDef& k : kKnobs) {
      if (!k.tweak) continue;
      drawKnob(k.x, k.y, false, norm01(k.param, disp[k.param]), hot[k.param]);
      label(k.x, k.y + 36.f, k.label, fMan8, 9.5f, 0.14f, mixc(cDim, cTxt, hot[k.param] * 0.6f), ALIGN_CENTER | ALIGN_MIDDLE);
      drawKnobValue(k, k.x, k.y + 53.f, 12.f);
    }
    // Echo time segments.
    label(hx, 377.f, "TIME", fMan8, 9.5f, 0.14f, cDim, ALIGN_LEFT | ALIGN_MIDDLE);
    const int cur = (int)std::lround(vals[yh::kEchoTime]);
    float x = hx;
    for (int i = 0; i < yh::kEchoChoices; ++i) {
      const char* s = yh::echoTimeName(i);
      const float w = textWidth(s, fMan8, 10.f, 0.14f) + 14.f;
      segs[i] = {x, 393.f, w, 23.f};
      const bool on = i == cur, hv = hover == hSeg + i;
      beginPath();
      roundedRect(x, 393.f, w, 23.f, 8.f);
      fillColor(on ? Color(255, 179, 138, 0.18f) : Color(255, 255, 255, hv ? 0.09f : 0.05f));
      fill();
      label(x + w * 0.5f + 0.7f, 404.5f, s, fMan8, 10.f, 0.14f, on ? cA1 : (hv ? cTxt : cDim), ALIGN_CENTER | ALIGN_MIDDLE);
      x += w + 4.f;
    }
  }

  void drawReel(float x, float y, float pack, float rot) {
    beginPath();
    circle(x, y, pack);
    fillColor(Color(58, 42, 44));
    fill();
    strokeColor(Color(255, 190, 160, 0.18f));
    strokeWidth(1.f);
    stroke();
    beginPath();
    circle(x, y, 17.f);
    fillColor(Color(26, 22, 34));
    fill();
    strokeColor(Color(255, 255, 255, 0.25f));
    strokeWidth(1.5f);
    stroke();
    beginPath();
    for (int k = 0; k < 3; ++k) {
      const float a = rot + (float)k * 2.0944f;
      moveTo(x + 6.f * std::cos(a), y + 6.f * std::sin(a));
      lineTo(x + 15.f * std::cos(a), y + 15.f * std::sin(a));
    }
    strokeColor(Color(255, 201, 168));
    strokeWidth(3.f);
    lineCap(ROUND);
    stroke();
    beginPath();
    circle(x, y, 4.f);
    fillColor(Color(255, 201, 168));
    fill();
  }

  void drawSide() {
    // Tape deck.
    beginPath();
    roundedRect(644.f, 70.f, 292.f, 132.f, 18.f);
    fillPaint(linearGradient(0, 70.f, 0, 202.f, Color(27, 23, 39), Color(18, 16, 25)));
    fill();
    strokeColor(cLine);
    strokeWidth(1.f);
    stroke();
    beginPath();
    roundedRect(666.f, 88.f, 248.f, 70.f, 35.f);
    fillPaint(linearGradient(0, 88.f, 0, 158.f, Color(255, 255, 255, 0.05f), Color(0, 0, 0, 0.25f)));
    fill();
    strokeColor(Color(255, 255, 255, 0.08f));
    stroke();
    beginPath();
    moveTo(728.f, 153.f);
    lineTo(790.f, 157.f);
    lineTo(852.f, 147.f);
    strokeColor(Color(74, 52, 51));
    strokeWidth(2.f);
    lineJoin(ROUND);
    stroke();
    drawReel(728.f, 123.f, 31.f, reelL);
    drawReel(852.f, 123.f, 24.f, reelR);

    // WOW / FLUTTER / DRIVE readout, spread like CSS space-between.
    char b1[8], b2[8], b3[8];
    std::snprintf(b1, sizeof(b1), "%d", (int)std::lround(vals[yh::kWow]));
    std::snprintf(b2, sizeof(b2), "%d", (int)std::lround(vals[yh::kFlutter]));
    std::snprintf(b3, sizeof(b3), "%d", (int)std::lround(vals[yh::kDrive]));
    const char* names[3] = {"WOW ", "FLUTTER ", "DRIVE "};
    const char* nums[3] = {b1, b2, b3};
    float wn[3], wv[3], tw = 0.f;
    for (int i = 0; i < 3; ++i) {
      wn[i] = textWidth(names[i], fMan8, 10.f, 0.16f);
      wv[i] = textWidth(nums[i], fMan8, 10.f, 0.16f);
      tw += wn[i] + wv[i];
    }
    const float gap = (244.f - tw) * 0.5f;
    float x = 668.f;
    for (int i = 0; i < 3; ++i) {
      label(x, 183.f, names[i], fMan8, 10.f, 0.16f, cDim, ALIGN_LEFT | ALIGN_MIDDLE);
      label(x + wn[i], 183.f, nums[i], fMan8, 10.f, 0.16f, cTxt, ALIGN_LEFT | ALIGN_MIDDLE);
      x += wn[i] + wv[i] + gap;
    }

    // Main knobs.
    for (const KnobDef& k : kKnobs) {
      if (k.tweak) continue;
      const float bx = k.x - 69.5f, by = k.y - 74.f;
      beginPath();
      roundedRect(bx, by, 139.f, 142.f, 18.f);
      fillColor(cPanel);
      fill();
      strokeColor(Color(255, 255, 255, 0.07f + 0.05f * hot[k.param]));
      strokeWidth(1.f);
      stroke();
      label(k.x, k.y - 55.f, k.label, fMan8, 10.5f, 0.2f, mixc(cDim, cTxt, hot[k.param] * 0.5f), ALIGN_CENTER | ALIGN_MIDDLE);
      drawKnob(k.x, k.y, true, norm01(k.param, disp[k.param]), hot[k.param]);
      drawKnobValue(k, k.x, k.y + 56.f, 14.f);
    }
  }

  void meterBar(float x, float y, float w, float v) {
    beginPath();
    roundedRect(x, y, w, 6.f, 3.f);
    fillColor(Color(255, 255, 255, 0.06f));
    fill();
    const float fw = w * v;
    if (fw < 1.f) return;
    beginPath();
    roundedRect(x, y, fw, 6.f, 3.f);
    fillPaint(linearGradient(x, 0, x + fw * 0.55f, 0, cA3, cA2));
    fill();
    save();
    scissor(x + fw * 0.55f, y - 1.f, fw * 0.45f + 1.f, 8.f);
    beginPath();
    roundedRect(x, y, fw, 6.f, 3.f);
    fillPaint(linearGradient(x + fw * 0.55f, 0, x + fw, 0, cA2, cA1));
    fill();
    restore();
  }

  void drawFooter() {
    label(24.f, 554.f, "IN", fMan8, 10.f, 0.18f, cDim, ALIGN_LEFT | ALIGN_MIDDLE);
    meterBar(56.f, 551.f, 150.f, mIn);
    label(224.f, 554.f, "OUT", fMan8, 10.f, 0.18f, cDim, ALIGN_LEFT | ALIGN_MIDDLE);
    meterBar(268.f, 551.f, 150.f, mOut);

    // Spectrum, 40 bars, each with its own vertical gradient.
    const float x0 = 436.f, x1 = 818.f, gap = 3.f, base = 569.f, hmax = 30.f;
    const float bw = (x1 - x0 - gap * (yhui::Spectrum::kBars - 1)) / yhui::Spectrum::kBars;
    for (int b = 0; b < yhui::Spectrum::kBars; ++b) {
      const float hgt = std::max(2.f, hmax * spec.bars[b]);
      const float x = x0 + (float)b * (bw + gap);
      beginPath();
      roundedRectVarying(x, base - hgt, bw, hgt, 2.f, 2.f, 0.f, 0.f);
      fillPaint(linearGradient(0, base - hgt, 0, base, Color(255, 179, 138, 0.75f), Color(156, 123, 255, 0.25f)));
      fill();
    }

    // AUTO GAIN chip.
    const bool on = vals[yh::kAutoGain] > 0.5f, hv = hover == hAuto;
    beginPath();
    roundedRect(kAutoX + 0.5f, kAutoY + 0.5f, kAutoW - 1.f, kAutoH - 1.f, 14.f);
    fillColor(hv ? Color(28, 24, 40) : cPanel);
    fill();
    strokeColor(on ? Color(255, 179, 138, 0.35f) : cLine);
    strokeWidth(1.f);
    stroke();
    label(kAutoX + kAutoW * 0.5f + 0.8f, kAutoY + kAutoH * 0.5f + 0.5f, "AUTO GAIN", fMan8, 10.f, 0.16f, on ? cTxt : cDim,
          ALIGN_CENTER | ALIGN_MIDDLE);
  }

  // NanoVG in this DPF has no per-corner radius call; build it from arcs.
  void roundedRectVarying(float x, float y, float w, float h, float rtl, float rtr, float rbr, float rbl) {
    moveTo(x, y + rtl);
    if (rtl > 0.f) arcTo(x, y, x + rtl, y, rtl); else lineTo(x, y);
    lineTo(x + w - rtr, y);
    if (rtr > 0.f) arcTo(x + w, y, x + w, y + rtr, rtr); else lineTo(x + w, y);
    lineTo(x + w, y + h - rbr);
    if (rbr > 0.f) arcTo(x + w, y + h, x + w - rbr, y + h, rbr); else lineTo(x + w, y + h);
    lineTo(x + rbl, y + h);
    if (rbl > 0.f) arcTo(x, y + h, x, y + h - rbl, rbl); else lineTo(x, y + h);
    closePath();
  }

  void drawChevron(float x, float y, bool left, const Color& c) {
    const float d = left ? 1.f : -1.f;
    beginPath();
    moveTo(x + 2.5f * d, y - 4.5f);
    lineTo(x - 2.5f * d, y);
    lineTo(x + 2.5f * d, y + 4.5f);
    strokeColor(c);
    strokeWidth(1.6f);
    lineCap(ROUND);
    lineJoin(ROUND);
    stroke();
  }

  bool modified() const {
    const yh::Preset& pr = yh::preset(presetIdx);
    for (int k = 0; k < yh::kParamCount - 1; ++k) {
      const yh::ParamDef& d = yh::paramDef(k);
      if (std::fabs(vals[k] - pr.v[k]) > 0.002f * (d.max - d.min)) return true;
    }
    return false;
  }

  void drawLogo() {
    const float cx = 37.f, cy = 34.f, r = 13.f;
    beginPath();
    circle(cx, cy, r + 18.f);
    fillPaint(radialGradient(cx, cy, r - 2.f, r + 16.f, Color(255, 111, 163, 0.3f), Color(255, 111, 163, 0.f)));
    fill();
    beginPath();
    circle(cx, cy, r);
    fillPaint(linearGradient(0, cy - r, 0, cy + r, cA2, cA3));
    fill();
    beginPath();
    circle(cx, cy - r + 0.62f * 2.f * r, 7.f);
    fillColor(Color(255, 210, 168));
    fill();
    // Dark stripes over the lower part, clipped to the circle as trapezoids.
    const float y0 = cy - r + 0.58f * 2.f * r;
    beginPath();
    for (float y = y0; y < cy + r; y += 4.f) {
      const float ya = y, yb = std::min(y + 2.f, cy + r);
      const float ha = std::sqrt(std::max(0.f, r * r - (ya - cy) * (ya - cy)));
      const float hb = std::sqrt(std::max(0.f, r * r - (yb - cy) * (yb - cy)));
      moveTo(cx - ha, ya);
      lineTo(cx + ha, ya);
      lineTo(cx + hb, yb);
      lineTo(cx - hb, yb);
      closePath();
    }
    fillColor(Color(13, 11, 22, 0.85f));
    fill();
    const float x = label(60.f, 35.f, "YOTA", fUnb7, 19.f, 0.06f, cTxt, ALIGN_LEFT | ALIGN_MIDDLE);
    label(x + 10.f, 35.f, "HAZE", fUnb3, 19.f, 0.06f, cA1, ALIGN_LEFT | ALIGN_MIDDLE);
  }

  void drawHeader() {
    drawLogo();

    // Preset pill.
    beginPath();
    roundedRect(kPillX + 0.5f, kPillY + 0.5f, kPillW - 1.f, kPillH - 1.f, 18.f);
    fillColor(hover == hName || menuOpen ? Color(27, 23, 39) : cPanel);
    fill();
    strokeColor(menuOpen ? Color(255, 179, 138, 0.3f) : cLine);
    strokeWidth(1.f);
    stroke();
    drawChevron(kPillX + 18.f, 34.f, true, hover == hPrev ? cTxt : cDim);
    drawChevron(kPillX + kPillW - 18.f, 34.f, false, hover == hNext ? cTxt : cDim);
    char sub[32];
    std::snprintf(sub, sizeof(sub), "PRESET %d / %d", presetIdx + 1, yh::kPresetCount);
    const float mx = kPillX + kPillW * 0.5f;
    label(mx + 0.9f, 23.f, sub, fMan6, 9.5f, 0.18f, cDim, ALIGN_CENTER | ALIGN_MIDDLE);
    const char* nm = yh::preset(presetIdx).name;
    label(mx + 0.15f, 40.f, nm, fMan6, 15.f, 0.02f, cTxt, ALIGN_CENTER | ALIGN_MIDDLE);
    if (modified()) {   // edited since the preset was loaded
      const float w = textWidth(nm, fMan6, 15.f, 0.02f);
      beginPath();
      circle(mx + w * 0.5f + 7.f, 36.5f, 2.6f);
      fillColor(cA1);
      fill();
    }

    // TWEAK button.
    const float tw = textWidth("TWEAK", fMan8, 11.f, 0.16f) + 32.f;
    const float tx = 888.f - tw;
    beginPath();
    roundedRect(tx + 0.5f, 17.5f, tw - 1.f, 33.f, 17.f);
    fillColor(hover == hTweak ? Color(28, 24, 40) : cPanel);
    fill();
    strokeColor(tweak ? Color(255, 179, 138, 0.35f) : cLine);
    strokeWidth(1.f);
    stroke();
    label(tx + tw * 0.5f + 0.9f, 34.5f, "TWEAK", fMan8, 11.f, 0.16f, tweak || hover == hTweak ? cTxt : cDim,
          ALIGN_CENTER | ALIGN_MIDDLE);
    tweakX = tx;
    tweakW = tw;
  }
  float tweakX = 808.f, tweakW = 80.f;

  void drawPower() {
    const bool on = vals[yh::kBypass] < 0.5f;
    const float k = 1.f - byAmt;
    beginPath();
    circle(kPwrX, kPwrY, kPwrR);
    fillPaint(radialGradient(kPwrX, kPwrY, kPwrR - 9.f, kPwrR, Color(255, 140, 120, 0.f), Color(255, 140, 120, 0.25f * k)));
    fill();
    beginPath();
    circle(kPwrX, kPwrY, kPwrR - 0.5f);
    strokeColor(mixc(Color(255, 255, 255, 0.12f), Color(255, 179, 138, 0.4f + (hover == hPower ? 0.25f : 0.f)), k));
    strokeWidth(1.f);
    stroke();
    // Icon from the mock's 24 x 24 SVG, scaled to 16 px.
    const float s = 16.f / 24.f, ox = kPwrX - 8.f, oy = kPwrY - 8.f;
    beginPath();
    moveTo(ox + 12.f * s, oy + 3.f * s);
    lineTo(ox + 12.f * s, oy + 11.f * s);
    const float acx = ox + 12.f * s, acy = oy + 12.21f * s, ar = 8.f * s;
    const float aa0 = std::atan2(6.6f - 12.21f, 6.3f - 12.f), aa1 = std::atan2(6.6f - 12.21f, 17.7f - 12.f);
    moveTo(acx + ar * std::cos(aa0), acy + ar * std::sin(aa0));
    arc(acx, acy, ar, aa0, aa1, NanoVG::CCW);
    strokeColor(on ? Color(255, 196, 160) : (hover == hPower ? cTxt : cDim));
    strokeWidth(2.4f * s);
    lineCap(ROUND);
    stroke();
  }

  void drawMenu() {
    const float h = kMenuPad * 2.f + kMenuRow * yh::kPresetCount;
    beginPath();
    rect(kMenuX - 40.f, kMenuY - 20.f, kMenuW + 80.f, h + 70.f);
    fillPaint(boxGradient(kMenuX, kMenuY + 10.f, kMenuW, h, 14.f, 40.f, Color(0, 0, 0, 0.55f), Color(0, 0, 0, 0.f)));
    fill();
    beginPath();
    roundedRect(kMenuX + 0.5f, kMenuY + 0.5f, kMenuW - 1.f, h - 1.f, 14.f);
    fillColor(Color(24, 20, 35, 0.98f));
    fill();
    strokeColor(Color(255, 255, 255, 0.09f));
    strokeWidth(1.f);
    stroke();
    for (int i = 0; i < yh::kPresetCount; ++i) {
      const float y = kMenuY + kMenuPad + kMenuRow * (float)i;
      const bool cur = i == presetIdx, hv = i == menuHover;
      if (hv) {
        beginPath();
        roundedRect(kMenuX + 6.f, y + 1.f, kMenuW - 12.f, kMenuRow - 2.f, 9.f);
        fillColor(Color(255, 255, 255, 0.06f));
        fill();
      }
      char num[4];
      std::snprintf(num, sizeof(num), "%d", i + 1);
      label(kMenuX + 22.f, y + kMenuRow * 0.5f, num, fMan8, 10.f, 0.1f, cDim, ALIGN_LEFT | ALIGN_MIDDLE);
      label(kMenuX + 48.f, y + kMenuRow * 0.5f, yh::preset(i).name, fMan6, 13.f, 0.02f, cur ? cA1 : (hv ? cTxt : Color(214, 206, 234)),
            ALIGN_LEFT | ALIGN_MIDDLE);
      if (cur) {
        beginPath();
        circle(kMenuX + kMenuW - 24.f, y + kMenuRow * 0.5f, 3.f);
        fillColor(cA1);
        fill();
      }
    }
  }

  // ---------------------------------------------------------------------------------------------- input

  static bool inRect(float x, float y, float rx, float ry, float rw, float rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
  }

  int hitTest(float x, float y) const {
    if (menuOpen) {
      const float h = kMenuPad * 2.f + kMenuRow * yh::kPresetCount;
      if (inRect(x, y, kMenuX, kMenuY, kMenuW, h)) {
        const int i = (int)std::floor((y - kMenuY - kMenuPad) / kMenuRow);
        return (i >= 0 && i < yh::kPresetCount) ? hMenu + i : hMenuOut;
      }
      if (inRect(x, y, kPillX, kPillY, kPillW, kPillH)) return hName;
      return hMenuOut;
    }
    if (inRect(x, y, kPillX, kPillY, 40.f, kPillH)) return hPrev;
    if (inRect(x, y, kPillX + kPillW - 40.f, kPillY, 40.f, kPillH)) return hNext;
    if (inRect(x, y, kPillX + 40.f, kPillY, kPillW - 80.f, kPillH)) return hName;
    if (inRect(x, y, tweakX, 17.f, tweakW, 34.f)) return hTweak;
    if ((x - kPwrX) * (x - kPwrX) + (y - kPwrY) * (y - kPwrY) <= (kPwrR + 2.f) * (kPwrR + 2.f)) return hPower;
    if (inRect(x, y, kAutoX, kAutoY, kAutoW, kAutoH)) return hAuto;
    for (const KnobDef& k : kKnobs) {
      if (k.tweak != tweak && k.tweak) continue;
      if (k.big) {
        if (inRect(x, y, k.x - 69.5f, k.y - 74.f, 139.f, 142.f)) return k.param;
      } else if (inRect(x, y, k.x - 40.f, k.y - 32.f, 80.f, 96.f)) {
        return k.param;
      }
    }
    if (tweak) {
      for (int i = 0; i < yh::kEchoChoices; ++i)
        if (inRect(x, y, segs[i].x, segs[i].y, segs[i].w, segs[i].h)) return hSeg + i;
      return hNone;
    }
    if (inRect(x, y, kPadX, kPadY, kPadW, kPadH)) return hPad;
    return hNone;
  }

  void setValue(int i, float v) {
    const yh::ParamDef& d = yh::paramDef(i);
    v = std::max(d.min, std::min(d.max, v));
    if (d.kind != yh::kFloat) v = std::round(v);
    vals[i] = v;
    setParameterValue((uint32_t)i, v);
  }
  void editOnce(int i, float v) {
    editParameter((uint32_t)i, true);
    setValue(i, v);
    editParameter((uint32_t)i, false);
  }

  void choosePreset(int i) {
    i = ((i % yh::kPresetCount) + yh::kPresetCount) % yh::kPresetCount;
    presetIdx = i;
    char b[8];
    std::snprintf(b, sizeof(b), "%d", i);
    setState("preset", b);
    const yh::Preset& pr = yh::preset(i);
    for (int k = 0; k < yh::kParamCount - 1; ++k) editOnce(k, pr.v[k]);
  }

  void padFromPointer() {
    const float lx = std::max(0.f, std::min(1.f, (padUX - kPadX - 30.f) / 540.f));
    const float ly = std::max(0.f, std::min(1.f, (kPadY + 416.f - padUY) / 386.f));
    setValue(yh::kHaze, lx * 100.f);
    setValue(yh::kSpace, ly * 100.f);
  }

  void endDrag() {
    if (drag == kDragKnob && dragParam >= 0) editParameter((uint32_t)dragParam, false);
    if (drag == kDragPad) {
      editParameter(yh::kHaze, false);
      editParameter(yh::kSpace, false);
    }
    drag = kDragNone;
    dragParam = -1;
  }

  bool onMouse(const MouseEvent& ev) override {
    lastInput = nowSeconds();
    if (ev.button != 1) return false;
    const float x = (float)ev.pos.getX(), y = (float)ev.pos.getY();
    if (!ev.press) {
      if (drag == kDragNone) return false;
      endDrag();
      repaint();
      return true;
    }
    if (drag != kDragNone) endDrag();
    const int h = hitTest(x, y);
    const bool dbl = h == lastClickHit && h != hNone && ev.time - lastClickTime < 350u;
    lastClickHit = dbl ? hNone : h;
    lastClickTime = ev.time;

    if (menuOpen) {
      if (h >= hMenu) choosePreset(h - hMenu);
      menuOpen = false;
      menuHover = -1;
      repaint();
      return true;
    }
    lastMX = x;
    lastMY = y;
    if (h >= 0 && h < yh::kParamCount) {
      if (dbl) {
        editOnce(h, yh::paramDef(h).def);
      } else {
        drag = kDragKnob;
        dragParam = h;
        dragNorm = norm01(h, vals[h]);
        editParameter((uint32_t)h, true);
      }
    } else if (h == hPad) {
      if (dbl) {
        editOnce(yh::kHaze, yh::paramDef(yh::kHaze).def);
        editOnce(yh::kSpace, yh::paramDef(yh::kSpace).def);
      } else {
        drag = kDragPad;
        padUX = x;
        padUY = y;
        editParameter(yh::kHaze, true);
        editParameter(yh::kSpace, true);
        padFromPointer();
      }
    } else if (h == hPrev) {
      choosePreset(presetIdx - 1);
    } else if (h == hNext) {
      choosePreset(presetIdx + 1);
    } else if (h == hName) {
      menuOpen = true;
      menuHover = -1;
    } else if (h == hTweak) {
      tweak = !tweak;
    } else if (h == hPower) {
      editOnce(yh::kBypass, vals[yh::kBypass] > 0.5f ? 0.f : 1.f);
    } else if (h == hAuto) {
      editOnce(yh::kAutoGain, vals[yh::kAutoGain] > 0.5f ? 0.f : 1.f);
    } else if (h >= hSeg && h < hSeg + yh::kEchoChoices) {
      editOnce(yh::kEchoTime, (float)(h - hSeg));
    } else {
      return false;
    }
    repaint();
    return true;
  }

  bool onMotion(const MotionEvent& ev) override {
    const float x = (float)ev.pos.getX(), y = (float)ev.pos.getY();
    const float fine = (ev.mod & DGL_NAMESPACE::kModifierShift) ? 0.1f : 1.f;
    if (drag == kDragKnob) {
      dragNorm = std::max(0.f, std::min(1.f, dragNorm + (lastMY - y) / 220.f * fine));
      setValue(dragParam, denorm(dragParam, dragNorm));
    } else if (drag == kDragPad) {
      padUX += (x - lastMX) * (fine < 1.f ? 0.2f : 1.f);
      padUY += (y - lastMY) * (fine < 1.f ? 0.2f : 1.f);
      padFromPointer();
    } else {
      const int h = hitTest(x, y);
      if (h != hover) lastInput = nowSeconds();
      hover = h;
      menuHover = h >= hMenu ? h - hMenu : -1;
      lastMX = x;
      lastMY = y;
      return false;
    }
    lastMX = x;
    lastMY = y;
    lastInput = nowSeconds();
    return true;
  }

  bool onScroll(const ScrollEvent& ev) override {
    lastInput = nowSeconds();
    const int h = hitTest((float)ev.pos.getX(), (float)ev.pos.getY());
    const float dy = (float)ev.delta.getY();
    if (dy == 0.f) return false;
    const float step = (ev.mod & DGL_NAMESPACE::kModifierShift) ? 0.004f : 0.025f;
    if (h >= 0 && h < yh::kParamCount && drag == kDragNone) {
      editOnce(h, denorm(h, norm01(h, vals[h]) + (dy > 0.f ? step : -step)));
      repaint();
      return true;
    }
    if (h == hPrev || h == hNext || h == hName) {
      if (!menuOpen) choosePreset(presetIdx + (dy > 0.f ? -1 : 1));
      repaint();
      return true;
    }
    return false;
  }

  DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UIHaze)
};

UI* createUI() { return new UIHaze(); }

END_NAMESPACE_DISTRHO
