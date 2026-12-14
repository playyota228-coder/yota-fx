#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace yota {

// A variable-speed read head with waveform-matched splices. Unlike a pair of
// continuously overlapping grains, most of the time only one voice is audible.
class PitchShifter {
    using Pair = std::array<float,2>;
    static constexpr int points = 32;
    std::array<Pair,points> reference{};
    std::array<float,points> positions{};
    Pair lag{}, origin{};
    double offset = 0, incoming = 0;
    float speed = 1, normalization = 1, envelope = 0;
    int length = 0, remaining = 0, refractory = 0;
    bool initialized = false;

    // Search work is spread across output samples, including the final
    // fine search and sub-sample peak fit. All candidates see the very same
    // section of source audio as the history buffer advances.
    int scan = 0, count = 0;
    float start = 0, spacing = 0, direction = 1, best = 0, coarse = 0;
    float energy = 0, score = 0, left = 0, middle = 0;

    void crossfade(double next, int samples, float correlation) {
        scan = 0;
        incoming = next;
        remaining = length = samples;
        normalization = 1.f - std::clamp(correlation, 0.f, 1.f);
    }

    template<class Buffer>
    float sample(const Buffer& history, int ch, float delay) const {
        const float x=history.tap(ch,delay);
        if (speed<=1.f || delay<=6.f) return x;
        // Before upshifting, attenuate source frequencies that would fold
        // back into the audible range. Symmetric half-band FIR, unity DC gain.
        const float amount=std::min(speed-1.f,std::clamp((delay-6)*.1f,0.f,1.f));
        const float band=.292f*(history.tap(ch,delay-1)+history.tap(ch,delay+1))
                        -.047f*(history.tap(ch,delay-3)+history.tap(ch,delay+3))
                        +.005f*(history.tap(ch,delay-5)+history.tap(ch,delay+5));
        return x+amount*(band-.5f*x);
    }

    template<class Buffer>
    void begin(const Buffer& history, float rate, float centre, float lookahead,
               int steps, float sign) {
        count = steps;
        direction = sign;
        start = std::max(.014f*rate, centre-.0125f*rate);
        spacing = (centre+.0125f*rate-start)/(count-1);
        energy = 0;
        score = -2;
        best = centre;
        scan = 1;
        for (int ch=0; ch<2; ++ch)
            origin[ch] = float(offset) + lag[ch] - lookahead;
        for (int i=0; i<points; ++i) {
            // Uneven spacing avoids regularly under-sampling cymbals and
            // upper harmonics. Slightly favour the middle of the overlap.
            const float x = (2.f*i+1.f)/points - 1.f;
            positions[i] = rate*.0045f*x*(.7f+.3f*x*x);
            for (int ch=0; ch<2; ++ch) {
                const float v = history.tap(ch,origin[ch]+positions[i]);
                reference[i][ch] = v;
                energy += v*v;
            }
        }
    }

    template<class Buffer>
    float similarity(const Buffer& history, float jump) const {
        float dot = 0, total = energy;
        const float shift = scan + direction*jump;
        for (int i=0; i<points; ++i) {
            const float d = shift + positions[i];
            for (int ch=0; ch<2; ++ch) {
                const float v = history.tap(ch,origin[ch]+d);
                dot += reference[i][ch]*v;
                total += v*v;
            }
        }
        // Joint stereo energy penalizes large changes of level and avoids
        // cancelling an out-of-phase stereo signal in a mono downmix.
        return 2.f*dot/(total+1.e-18f);
    }

    template<class Buffer>
    void search(const Buffer& history, int fade) {
        const int fine = scan-count;
        if (fine<=17) {
            const float candidate = fine<=0 ? start+(scan-1)*spacing
                                            : coarse+(fine-9)*spacing*.125f;
            const float s = similarity(history,candidate);
            if (s>score) {best=candidate; score=s;}
            if (fine==0) coarse=best;
        } else if (fine==18) {
            left=similarity(history,best-.5f);
        } else if (fine==19) {
            middle=similarity(history,best);
        } else {
            const float right=similarity(history,best+.5f);
            const float curvature=2*middle-left-right;
            if (curvature>1.e-7f)
                best+=std::clamp(.25f*(right-left)/curvature,-.5f,.5f);
            crossfade(std::max(0.,offset+direction*best),fade,score);
            return;
        }
        ++scan;
    }

public:
    void reset() { *this=PitchShifter{}; }

    template<class Buffer>
    Pair read(const Buffer& history, float sampleRate, float ratio,
              float spanSamples, float lagLeft, float lagRight) {
        const float rate=std::clamp(sampleRate,8000.f,768000.f);
        const float target=std::clamp(ratio,.4f,2.f);
        const Pair requested{std::max(1.f,lagLeft),std::max(1.f,lagRight)};
        const float centre=.01f*rate+.4f*std::clamp(spanSamples,.014f*rate,.16f*rate);
        const int steps=std::clamp(int(.0035f*rate),24,216);
        const int fade=int(rate*.007f);
        if (!initialized) {
            speed=target;
            lag=requested;
            if (speed>1) offset=centre+.024f*rate;
            initialized=true;
        }
        const float nextSpeed=speed+(target-speed)*(1.f/(rate*.002f));
        speed=(nextSpeed==speed || std::abs(target-nextSpeed)<.00002f) ? target : nextSpeed;
        for (int ch=0; ch<2; ++ch)
            lag[ch]+=std::clamp(requested[ch]-lag[ch],-.25f,.25f);

        // A new, strong attack can be lost in the part skipped by a
        // downward splice. Catch it just before it reaches the requested lag.
        const float ahead=std::min({lag[0]-1.f,lag[1]-1.f,rate*.003f});
        const float peak=std::max(std::abs(history.tap(0,lag[0]-ahead)),
                                  std::abs(history.tap(1,lag[1]-ahead)));
        const bool attack=peak>.008f+4.f*envelope && refractory==0;
        envelope+=(peak-envelope)*(1.f/(rate*.018f));
        if (envelope<1.e-24f) envelope=0;
        if (refractory>0) --refractory;
        if (attack) refractory=int(.055f*rate);

        if (!remaining) {
            const float lookahead=speed*(steps+20+.5f*fade);
            const float guard=lookahead+.0046f*rate+3;
            if (speed==1.f) {
                scan=0;
                if (offset>0) crossfade(0,fade,1);
            } else if (attack && speed<1 && offset>.003f*rate && ahead>=rate*.0008f) {
                crossfade(0,int(ahead),1);
            } else if (speed>1 && offset<.002f*rate) {
                crossfade(centre+guard,fade,1);
            } else if (scan && ((speed>1) == (direction>0))) {
                search(history,fade);
            } else {
                scan=0;
                if (speed<1 && offset>=guard+centre+.0125f*rate)
                    begin(history,rate,centre,lookahead,steps,-1);
                else if (speed>1 && offset<=guard)
                    begin(history,rate,centre,lookahead,steps,1);
            }
        }

        Pair result{};
        float weight=0, scale=1;
        if (remaining) {
            const float t=1.f-float(remaining)/length;
            weight=t*t*(3-2*t);
            // Constant amplitude for aligned tones, equal power for noise.
            scale=1.f/std::sqrt(1.f-2.f*normalization*weight*(1.f-weight));
        }
        for (int ch=0; ch<2; ++ch) {
            const float old=sample(history,ch,lag[ch]+float(offset));
            result[ch]=old;
            if (remaining) {
                const float next=sample(history,ch,lag[ch]+float(incoming));
                result[ch]=scale*(old+weight*(next-old));
            }
        }
        offset=std::max(0.,offset+1.-speed);
        if (remaining) {
            incoming=std::max(0.,incoming+1.-speed);
            if (--remaining==0) offset=incoming;
        }
        return result;
    }
};

} // namespace yota
