#include "Pitch.hpp"
#include "Engine.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace yota;

void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

// Fit the expected sinusoid and measure everything left over. This catches
// pitch drift and the sidebands of the old continuously overlapping voices.
struct Purity {
    double sine=0, cosine=0, power=0;
    int samples=0;
    void add(float value, double phase) {
        sine+=value*std::sin(phase);
        cosine+=value*std::cos(phase);
        power+=double(value)*value;
        ++samples;
    }
    double residual() const {
        // The measurement interval contains an integer number of cycles.
        return std::sqrt(std::max(0.,1.-2.*(sine*sine+cosine*cosine)/(samples*power)));
    }
};

void tone(int rate, int hz, float ratio, float seconds) {
    History history;
    history.prepare(size_t(.45*rate)+8);
    PitchShifter pitch;
    const float span=seconds*rate, lag=.008f*rate;
    double oldPhase=0;
    Purity before, after;
    for (int i=0; i<rate*3; ++i) {
        const auto out=pitch.read(history,float(rate),ratio,span,lag,lag);
        check(std::abs(out[0]+out[1])<1.e-6f,"stereo heads lost alignment");
        // Baseline from the previous fixed, two-grain pitch shifter.
        oldPhase=fract(oldPhase+(1.-ratio)/span);
        const float w=.5f-.5f*wave(oldPhase+.25);
        const float old=w*history.tap(0,lag+span*float(oldPhase))
                      +(1-w)*history.tap(0,lag+span*float(fract(oldPhase+.5)));
        if (i>=rate) {
            const double angle=tau*hz*ratio*i/rate;
            before.add(old,angle);
            after.add(out[0],angle);
        }
        const float x=wave(double(hz)*i/rate);
        history.push({x,-x});
    }
    std::cout << rate << " Hz, " << hz << " Hz x " << ratio
              << ", residual RMS " << before.residual() << " -> " << after.residual() << '\n';
    check(after.power>.45*after.samples && after.power<.55*after.samples,
          "shifted tone lost level");
    check(after.residual()<.035 && after.residual()<.25*before.residual(),
          "pitch error or excessive modulation sidebands");
}

void automation() {
    constexpr int rate=48000;
    PitchShifter pitch;
    History history;
    history.prepare(size_t(.45*rate)+8);
    Stereo last{};
    int attacks=0;
    for (int i=0; i<rate*3; ++i) {
        const float ratio=i<rate/2 ? 1.f : i<rate ? .5f : i<rate*2 ? 2.f : 1.f;
        const auto out=pitch.read(history,rate,ratio,i<rate ? 672.f : 7680.f,317.f,461.f);
        if (i<rate/2 || i>rate*5/2)
            check(out[0]==history.tap(0,317) && out[1]==history.tap(1,461),
                  "unity ratio added grain latency");
        for (int ch=0;ch<2;++ch)
            check(std::abs(out[ch]-last[ch])<.15f,"discontinuity during automation");
        history.push({wave(181.*i/rate),wave(237.*i/rate)});
        last=out;
    }
    pitch.reset();
    history.clear();
    last={};
    for (int i=0; i<rate; ++i) {
        const auto out=pitch.read(history,rate,.5f,4416,384,384);
        if (out[0]>.5f && last[0]<=.5f) ++attacks;
        last=out;
        const float x=i%9600<16 ? 1.f : 0.f;
        history.push({x,x});
    }
    check(attacks==5,"lost or repeated isolated attacks");
}

void aliasRejection() {
    constexpr int rate=48000;
    History history;
    history.prepare(size_t(.45*rate)+8);
    PitchShifter pitch;
    double power=0;
    for (int i=0; i<rate; ++i) {
        const auto out=pitch.read(history,rate,2.f,.059f*rate,384,384);
        if (i>=rate/2) power+=out[0]*out[0];
        const float x=wave(18000.*i/rate);
        history.push({x,x});
    }
    check(std::sqrt(4*power/rate)<.05,"excessive foldback after upshift");
}
}

int main() {
    try {
        tone(44100,330,.5f,.092f);
        tone(48000,440,.75f,.092f);
        tone(48000,110,1.5f,.059f);
        tone(96000,523,2.f,.059f);
        automation();
        aliasRejection();
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
