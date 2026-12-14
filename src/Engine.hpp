#pragma once
#include "Styles.hpp"
#include "Detail.hpp"
#include "Texture.hpp"
#include <vector>

namespace yota {
using Stereo = std::array<float,2>;
constexpr double tau = 6.283185307179586;
inline double fract(double x) {return x - std::floor(x);}
inline float wave(double phase) {return static_cast<float>(std::sin(tau*phase));}
inline float filter(float& z, float x, float k) { z += k*(x-z); if(std::abs(z)<1e-24f) z=0; return z; }

class History {
    std::vector<Stereo> buf;
    size_t head = 0;
public:
    void prepare(size_t size) { buf.resize(size); clear(); }
    void clear() { std::fill(buf.begin(),buf.end(),Stereo{}); head=0; }
    void push(Stereo x) {buf[head]=x; if(++head==buf.size()) head=0;}
    float tap(int channel, float delay) const {
        const float n=std::clamp(delay,1.f,float(buf.size()-2));
        const size_t d=size_t(n);
        const size_t i=head>=d ? head-d : head+buf.size()-d;
        const float a=buf[i][channel], b=buf[i==0 ? buf.size()-1 : i-1][channel];
        return a + (b-a)*(n-float(d));
    }
};

// Four different delays with an orthogonal feedback matrix. Loss in each loop
// controls the decay independently of the dry/wet blend.
class Room {
    struct Line {
        std::vector<float> samples;
        size_t pos=0;
        float lp=0;
    };
    Line lines[4];
public:
    void prepare(float rate, bool large) {
        constexpr float ms[]{37.1f,43.7f,53.1f,61.7f};
        for(int i=0;i<4;++i)
            lines[i].samples.resize(size_t(ms[i]*rate*(large ? .0016f : .00065f))|1);
        clear();
    }
    void clear() {
        for(auto& l:lines) { std::fill(l.samples.begin(),l.samples.end(),0.f); l.pos=0; l.lp=0; }
    }
    Stereo process(Stereo in,float feedback,float hf) {
        float z[4], sum=0;
        for(int i=0;i<4;++i) {
            auto& l=lines[i]; z[i]=filter(l.lp,l.samples[l.pos],hf); sum+=z[i];
        }
        for(int i=0;i<4;++i) {
            auto& l=lines[i];
            l.samples[l.pos]=.47f*in[i&1]*(i==3?-1.f:1.f) + feedback*(.5f*sum-z[i]);
            if(++l.pos==l.samples.size()) l.pos=0;
        }
        return {z[0]+z[2],z[1]-z[3]};
    }
};

class Engine {
    const Style type;
    float rate=48000, glide=0;
    double t=0, grain=0, clock=0, phase=0, flutterPhase=0;
    // Crossfade stationary echo taps. Finish each fade before accepting the
    // next value, even when a host is sending rapid division changes.
    struct EchoTap {
        float from=0, to=0, blend=1;
        float read(const History& line,int ch,float delay,float increment) {
            if (to==0) to=delay;
            if (blend>=1 && to!=delay) {from=to; to=delay; blend=0;}
            const float next=line.tap(ch,to);
            if (blend>=1) return next;
            blend=std::min(1.f,blend+increment);
            return (1-blend)*line.tap(ch,from)+blend*next;
        }
    };
    std::array<EchoTap,2> taps{};
    struct Slice {
        int quarter=-1, grid=4, index=-1, division=1, back=1;
        double swing=0;
        bool active=false, reverse=false;
    } slice;
    Values smooth{};
    bool first=true;
    History source, echo;
    Room room;
    Stereo tone{}, lowpass{}, held{}, bass{}, treble{};
    float envelope=0, textureEnvelope=0;
    Texture texture;
    int hold=0;
    uint64_t elapsed=0;
    float cutoff(float hz) const {return 1.f-std::exp(-float(tau)*hz/rate);}
    float detail(int knob) const {return plain(type,knob,smooth[D1+knob]);}

    // Read two overlapping grains whose delay increases at 1 - playback rate.
    float pitched(int ch,float span,float lag) const {
        const float weight=.5f-.5f*wave(grain+.25);
        const float a=source.tap(ch,lag+span*float(grain));
        const float b=source.tap(ch,lag+span*float(fract(grain+.5)));
        return weight*a+(1.f-weight)*b;
    }

    Stereo slices(Stereo in, float a,float b,float c,double beat) {
        // Each pair keeps its original total length. Change the grid only at
        // shared quarter-note boundaries and other discrete choices at cuts.
        if (slice.quarter!=int(clock)) {
            slice.quarter=int(clock);
            slice.grid=int(detail(0))/4;
            slice.swing=detail(2)*.01;
            slice.index=-1;
        }
        const double pair=clock*slice.grid*.5;
        const double local=fract(pair)*2;
        const bool odd=local>=1+slice.swing;
        const int index=int(pair)*2+int(odd);
        const double duration=1+(odd ? -slice.swing : slice.swing);
        const double progress=(local-(odd ? 1+slice.swing : 0))/duration;
        const double base=beat/slice.grid;
        const double unit=base*duration;
        if (slice.index!=index) {
            slice.index=index;
            constexpr int order[]{0,10,5,2,14,7,12,3,9,6,1,13,11,4,8,15};
            const int step=(index+16+3*(int(detail(1))-5))%16;
            // 11 is coprime with every selectable history length (1..7).
            slice.back=1+(step*11)%int(detail(4));
            slice.reverse=((step*11+3)%16)<16*c;
            slice.division=b>.75f ? 4 : b>.35f ? 2 : 1;
            slice.active=index%16!=0 && a*16.f>=order[step] && elapsed+1>=base*(slice.back+1);
        }
        if (!slice.active) return in;
        const double length=unit/slice.division;
        const double position=fract(progress*slice.division)*length;
        // Odd lookback distances include one unequal member of a swung pair.
        const double previous=base*(slice.back+(slice.back%2 ? 1-duration : 0));
        const double offset=std::max(length,previous)+unit*progress-position;
        const float delay=float(slice.reverse ? offset-length+2*position+1 : offset);
        const float edge=float(std::min(position,length-position));
        const float fade=std::min(1.f,edge/(rate*.001f*detail(3)));
        const float pan=detail(5)*(odd ? -.01f : .01f);
        for(int ch=0;ch<2;++ch) {
            const float cut=source.tap(ch,delay)*std::sqrt(1+(ch ? pan : -pan));
            in[ch]+=fade*(cut-in[ch]);
        }
        return in;
    }

public:
    explicit Engine(Style s) : type(s) {}
    void prepare(double sampleRate) {
        rate=std::isfinite(sampleRate) ? std::clamp(float(sampleRate),8000.f,768000.f) : 48000.f;
        glide=cutoff(22.f);
        // At 30 BPM a swung eighth can reach 1.4 s and seven steps of
        // lookback plus the current slice span up to eight seconds.
        source.prepare(size_t(rate*(type==Breaks ? 8.f : .45f))+8);
        echo.prepare(type==Synth ? size_t(rate*3.f)+8 : type==Aero ? size_t(rate*.34f)+8 : 8);
        room.prepare(rate,type==Dream);
        reset();
    }
    void reset() {
        source.clear(); echo.clear(); room.clear();
        t=grain=clock=phase=flutterPhase=0; first=true; elapsed=hold=0;
        taps={}; slice={};
        tone={}; lowpass={}; held={}; bass={}; treble={}; envelope=textureEnvelope=0;
        texture.reset(type,rate);
    }
    // beatPosition is in quarter notes. A negative value means a free-running clock.
    void process(const float* const* inputs,float* const* outputs,uint32_t frames,
                 const Values& target,double bpm,double beatPosition=-1) {
        const double beat=rate*60./(std::isfinite(bpm) && bpm>=30 && bpm<=500 ? bpm : 120.);
        if(beatPosition>=0 && std::isfinite(beatPosition)) clock=std::fmod(beatPosition,4.);
        if(first) {smooth=target; first=false;}
        Stereo delay{};
        if (type==Synth) delay.fill(float(beat*plain(Synth,0,target[D1])));
        if (type==Aero) delay={rate*.001f*plain(Aero,2,target[D3]),rate*.001f*plain(Aero,3,target[D4])};
        for(uint32_t f=0;f<frames;++f) {
            for(int i=0;i<params;++i) {
                float delta=target[i]-smooth[i];
                const float next=smooth[i]+glide*delta;
                smooth[i]=(std::abs(delta)<.0005f || next==smooth[i]) ? target[i] : next;
            }
            const float a=smooth[A]*.01f, b=smooth[B]*.01f, c=smooth[C]*.01f;
            Stereo in{inputs[0][f],inputs[1][f]}, wet{}, send{};
            for(auto& x:in) x=std::isfinite(x) ? std::clamp(x,-32.f,32.f) : 0.f;
            switch(type) {
            case Aero: {
                const float depth=detail(1)*.001f*a, feedback=detail(4)*.01f*b;
                const float spread=detail(5)*.01f;
                for(int j=0;j<2;++j) {
                    const float bright=in[j]-filter(tone[j],in[j],cutoff(3600));
                    const float chorus=source.tap(j,rate*(.012f+depth*wave(phase+j*spread)));
                    const float drop=taps[j].read(echo,1-j,delay[j],50.f/rate);
                    send[j]=in[j]+drop*feedback;
                    wet[j]=in[j]*(1-.29f*a)+.5f*a*chorus+.7f*b*drop+.78f*c*bright;
                }
                phase=fract(phase+detail(0)/rate);
                echo.push(send);
                auto shimmer=room.process(wet,.42f+.31f*c,cutoff(11000));
                for(int j=0;j<2;++j) wet[j]=.87f*wet[j]+.45f*c*shimmer[j];
                break;
            }
            case Dream: {
                const float predelay=detail(0)*.001f;
                const float depth=std::min(detail(4)*.001f,.76f*predelay)*b;
                const float early=detail(5)*.01f;
                for(int j=0;j<2;++j) {
                    const float lag=predelay+depth*(wave(phase+j*.042)+.25f*wave(t*.71));
                    const float floating=source.tap(j,rate*lag);
                    send[j]=filter(tone[j],early*in[j]+(1-early)*floating,cutoff(900+10000*(1-a)*(1-a)));
                }
                phase=fract(phase+detail(3)/rate);
                // Approximate low-frequency RT60 from the mean 78.24 ms delay.
                const float feedback=std::exp(-.54046f/detail(1));
                auto tail=room.process(send,feedback,cutoff(detail(2)));
                for(int j=0;j<2;++j) wet[j]=(.95f-.33f*c)*send[j]+(.15f+.66f*c)*tail[j];
                break;
            }
            case Weird: {
                const float span=detail(0)*.001f*rate;
                const float ratio=(.98f-.16f*b)*std::exp2(detail(1)/12.f);
                grain=fract(grain+(1.-ratio)/span);
                const bool capture=--hold<=0;
                if(capture) hold=1+int(c*c*rate*.001f*detail(5));
                const float wobble=wave(phase+.13*wave(t*2.73))+.29f*wave(t*3.07);
                phase=fract(phase+detail(3)/rate);
                const float bendLag=detail(4)*.001f+.014f*a*wobble;
                const float ghostLag=detail(2)*.001f;
                const float quant=std::exp2(15.f-10.f*c);
                for(int j=0;j<2;++j) {
                    const float bent=source.tap(j,rate*bendLag);
                    const float ghost=pitched(1-j,span,rate*(ghostLag+.017f*j));
                    const float x=(1-.6f*a)*in[j]+a*.82f*bent+.69f*b*ghost;
                    if(capture) held[j]=std::round(x*quant)/quant;
                    wet[j]=x+c*(held[j]-x);
                }
                break;
            }
            case Synth: {
                const float gain=1.f+a*a*7.f;
                const float drive=gain*std::exp2(detail(5)/6.0205999f);
                const float depth=detail(4)*.001f*b, feedback=detail(1)*.01f*c;
                const float damping=cutoff(detail(2));
                for(int j=0;j<2;++j) {
                    const float voice=source.tap(j,rate*(.017f+depth*wave(phase+.5*j)));
                    const float harmonics=std::tanh(in[j]*drive)/std::sqrt(gain);
                    const float tap=taps[j].read(echo,1-j,delay[j],50.f/rate);
                    const float repeat=filter(lowpass[j],tap,damping);
                    send[j]=harmonics+feedback*repeat;
                    wet[j]=(.88f-.24f*b)*harmonics+.55f*b*voice+.76f*c*repeat;
                }
                phase=fract(phase+detail(3)/rate);
                echo.push(send);
                break;
            }
            case Breaks: wet=slices(in,a,b,c,beat); break;
            case Vapor: {
                const float ratio=std::exp2(detail(1)/1200.f-a);
                const float span=rate*.001f*detail(0);
                grain=fract(grain+(1.-ratio)/span);
                const float wow=detail(3)*.001f*wave(phase);
                const float saturation=1+.01f*detail(5)*c;
                for(int j=0;j<2;++j) {
                    const float flutter=wow+.00047f*wave(flutterPhase+.06*j);
                    const float tape=pitched(j,span,rate*(.008f+b*flutter));
                    const float soft=filter(tone[j],tape,cutoff(1800+11500*(1-c)*(1-c)));
                    wet[j]=std::tanh(soft*saturation)*(1-.24f*c);
                }
                phase=fract(phase+detail(2)/rate);
                flutterPhase=fract(flutterPhase+detail(4)/rate);
                break;
            }
            default: wet=in;
            }
            source.push(in);
            // Shape only the wet signal. Keeping the envelope stereo-linked
            // prevents a transient on one channel from moving the image.
            const float peak=std::max(std::abs(in[0]),std::abs(in[1]));
            const float ms=peak>envelope ? 1.6f : std::max(smooth[Release],40.f);
            filter(envelope,peak,1-std::exp(-1000.f/(rate*ms)));
            const float duck=1.f/(1.f+smooth[Duck]*.075f*envelope);
            filter(textureEnvelope,peak,1-std::exp(-1.f/(rate*(peak>textureEnvelope?.003f:.25f))));
            const Stereo layer=texture.next(textureEnvelope,clock);
            const float hp=cutoff(std::max(10.f,smooth[LowCut]));
            const float lp=cutoff(smooth[HighCut]);
            for(int j=0;j<2;++j) {
                wet[j]+=smooth[TextureLevel]*.01f*layer[j];
                wet[j]-=filter(bass[j],wet[j],hp)*std::min(smooth[LowCut]*.1f,1.f);
                const float dark=filter(treble[j],wet[j],lp);
                wet[j]+=std::min(1.f,(20000.f-smooth[HighCut])*.001f)*(dark-wet[j]);
            }
            const float mid=.5f*(wet[0]+wet[1]);
            const float side=.005f*smooth[StereoWidth]*(wet[0]-wet[1]);
            wet={duck*(mid+side),duck*(mid-side)};
            const float bypass=smooth[Bypass];
            const float gain=std::exp2(smooth[Output]/6.0205999f);
            for(int j=0;j<2;++j) {
                const float blend=smooth[Mix]*.01f;
                const float x=((1.f-blend)*in[j]+blend*wet[j])*gain;
                outputs[j][f]=bypass==1 ? in[j] : x+bypass*(in[j]-x);
            }
            t+=1./rate; if(t>=100) t-=100;
            clock+=1./beat; if(clock>=4.) clock-=4.;
            ++elapsed;
        }
    }
};
}
