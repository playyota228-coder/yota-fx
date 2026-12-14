#include "DistrhoPlugin.hpp"
#include "Engine.hpp"

START_NAMESPACE_DISTRHO
class Effect final : public Plugin {
    static constexpr auto& spec=yota::specs[YOTA_INDEX];
    yota::Values values=spec.presets[0].value;
    yota::Engine engine{yota::Style(YOTA_INDEX)};
public:
    Effect(): Plugin(yota::params,0,0) { engine.prepare(getSampleRate()); }
    const char* getLabel() const override { return "Yota_" YOTA_KEY; }
    const char* getDescription() const override { return spec.tag; }
    const char* getMaker() const override { return "Yota FX"; }
    const char* getHomePage() const override { return "https://github.com/playyota228-coder/yota-fx"; }
    const char* getLicense() const override { return "Copyright 2026 playyota228-coder"; }
    uint32_t getVersion() const override { return d_version(0,1,0); }
    void initAudioPort(bool input,uint32_t index,AudioPort& port) override {
        port.groupId=kPortGroupStereo;
        Plugin::initAudioPort(input,index,port);
    }
    void initParameter(uint32_t i,Parameter& p) override {
        if(i==yota::Bypass) { p.initDesignation(kParameterDesignationBypass); return; }
        p.name=i>=yota::D1 ? yota::details[YOTA_INDEX][i-yota::D1].name : yota::label(spec,i);
        p.symbol=yota::label(spec,i); p.symbol.replace(' ','_');
        p.unit=i==yota::Output ? "dB" : i==yota::Release ? "ms" :
            (i==yota::LowCut || i==yota::HighCut) ? "Hz" : "%";
        p.hints=kParameterIsAutomatable;
        p.ranges.min=yota::low(i); p.ranges.max=yota::high(i);
        p.ranges.def=spec.presets[0].value[i];
    }
    float getParameterValue(uint32_t i) const override {return i<values.size()?values[i]:0;}
    void setParameterValue(uint32_t i,float x) override {
        if(i<values.size()) values[i]=yota::limit(i,x);
    }
    void activate() override {engine.reset();}
    void sampleRateChanged(double rate) override {engine.prepare(rate);}
    void run(const float** in,float** out,uint32_t n) override {
        const auto& time=getTimePosition();
        const auto& pos=time.bbt;
        double quarter=-1;
        if(time.playing && pos.valid && pos.ticksPerBeat>0 && pos.beatType>0)
            quarter=((pos.bar-1)*double(pos.beatsPerBar)+pos.beat-1+pos.tick/pos.ticksPerBeat)*4./pos.beatType;
        engine.process(in,out,n,values,pos.valid ? pos.beatsPerMinute : 120.,quarter);
    }
};
Plugin* createPlugin() {return new Effect;}
END_NAMESPACE_DISTRHO
