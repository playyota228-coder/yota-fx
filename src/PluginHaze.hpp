// Yota Haze: DPF wrapper around yh::Engine. The panel reads meters and the scope through direct access.
#pragma once
#include "DistrhoPlugin.hpp"
#include "dsp/Engine.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

START_NAMESPACE_DISTRHO

class PluginHaze : public Plugin {
 public:
  PluginHaze() : Plugin(yh::kParamCount, yh::kPresetCount, 1) {
    engine.prepare(getSampleRate());
    setLatency(engine.latency());
  }

  // Read by the panel (direct access, same process).
  yh::Engine engine;
  std::atomic<int> currentPreset{0};

 protected:
  const char* getLabel() const override { return "YotaHaze"; }
  const char* getDescription() const override {
    return "Lo-fi tape and atmosphere for the whole track: wow and flutter, saturation, dust, big reverb, shimmer, tape echo.";
  }
  const char* getMaker() const override { return "Yota FX"; }
  const char* getHomePage() const override { return "https://github.com/playyota228-coder/yota-fx"; }
  const char* getLicense() const override { return "ISC"; }
  uint32_t getVersion() const override { return d_version(1, 0, 0); }

  void initAudioPort(bool input, uint32_t index, AudioPort& port) override {
    port.groupId = kPortGroupStereo;
    Plugin::initAudioPort(input, index, port);
  }

  void initParameter(uint32_t index, Parameter& p) override {
    if (index == yh::kBypass) {
      p.initDesignation(kParameterDesignationBypass);
      return;
    }
    const yh::ParamDef& d = yh::paramDef((int)index);
    p.name = d.name;
    p.symbol = d.symbol;
    p.unit = d.unit;
    p.ranges.min = d.min;
    p.ranges.max = d.max;
    p.ranges.def = d.def;
    p.hints = kParameterIsAutomatable;
    if (d.logScale) p.hints |= kParameterIsLogarithmic;
    if (d.kind == yh::kToggle) p.hints |= kParameterIsBoolean | kParameterIsInteger;
    if (d.kind == yh::kChoice) {
      p.hints |= kParameterIsInteger;
      ParameterEnumerationValue* v = new ParameterEnumerationValue[yh::kEchoChoices];
      for (int i = 0; i < yh::kEchoChoices; ++i) {
        v[i].value = (float)i;
        v[i].label = yh::echoTimeName(i);
      }
      p.enumValues.count = yh::kEchoChoices;
      p.enumValues.restrictedMode = true;
      p.enumValues.values = v;
      p.enumValues.deleteLater = true;
    }
  }

  void initProgramName(uint32_t index, String& name) override { name = yh::preset((int)index).name; }

  void initState(uint32_t index, State& state) override {
    if (index != 0) return;
    state.key = "preset";
    state.defaultValue = "0";
    state.label = "Preset";
    state.hints = kStateIsOnlyForDSP;
  }

  float getParameterValue(uint32_t index) const override { return engine.param((int)index); }
  void setParameterValue(uint32_t index, float value) override { engine.setParam((int)index, value); }

  void loadProgram(uint32_t index) override {
    engine.loadPreset((int)index);
    currentPreset.store((int)index);
  }

  String getState(const char* key) const override {
    if (std::strcmp(key, "preset") != 0) return String();
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%d", currentPreset.load());
    return String(buf);
  }

  void setState(const char* key, const char* value) override {
    if (std::strcmp(key, "preset") != 0 || value == nullptr) return;
    const int i = std::atoi(value);
    if (i >= 0 && i < yh::kPresetCount) currentPreset.store(i);
  }

  void activate() override { engine.reset(); }

  void sampleRateChanged(double newSampleRate) override {
    engine.prepare(newSampleRate);
    setLatency(engine.latency());
  }

  void run(const float** inputs, float** outputs, uint32_t frames) override {
    const TimePosition& t = getTimePosition();
    const double bpm = t.bbt.valid ? t.bbt.beatsPerMinute : 0.0;
    engine.process(inputs[0], inputs[1], outputs[0], outputs[1], frames, bpm);
  }

 private:
  DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginHaze)
};

END_NAMESPACE_DISTRHO
