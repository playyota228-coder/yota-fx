#pragma once
#include "Styles.hpp"
#include "Detail.hpp"
#include "Texture.hpp"
#include "Pitch.hpp"
#include "Room.hpp"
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

class Engine {
    const Style type;
    float rate=48000, glide=0;
    PitchShifter shifter;
    double t=0, clock=0, phase=0, flutterPhase=0;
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
    Stereo glassTone{}, color{}, band{}, tone{}, lowpass{}, held{}, bass{}, treble{};
    float envelope=0, textureEnvelope=0;
    Texture texture;
    int hold=0;
    uint64_t elapsed=0;
    float cutoff(float hz) const {return 1.f-std::exp(-float(tau)*hz/rate);}
    float detail(int knob) const {return plain(type,knob,smooth[D1+knob]);}

    // Two staggered reverse windows read the preceding phrase at normal
    // speed. The weights sum to unity, including at the wrap of either head.
    float reverse(int ch, double progress, float size) const {
        const float x=float(fract(progress)), y=float(fract(progress+.5));
        const float w=2*std::min(x,1-x);
        const float a=w*w*(3-2*w);
        return a*source.tap(ch,1+2*x*size)+(1-a)*source.tap(ch,1+2*y*size);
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
            // Rotate the fill across four bars but leave the downbeat intact.
            const int bar=int(clock)/4;
            const int step=(index+16+3*(int(detail(1))-5)+5*bar)%16;
            // 11 is coprime with every selectable history length (1..7).
            slice.back=1+(step*11)%int(detail(4));
            slice.reverse=((step*11+3)%16)<16*c;
            const float accent=float((7*step+3*bar)%16)/16;
            slice.division=b>.73f && accent<b-.36f ? 4 : accent<b*.78f ? 2 : 1;
            const bool anchor=index%(slice.grid*4)==0 || (index%slice.grid==0 && a<.85f);
            slice.active=!anchor && a>0 && a*16.f>=order[step] && elapsed+1>=base*(slice.back+1);
        }
        if (!slice.active) return in;
        const double length=unit/slice.division;
        const double position=fract(progress*slice.division)*length;
        // Odd lookback distances include one unequal member of a swung pair.
        const double previous=base*(slice.back+(slice.back%2 ? 1-duration : 0));
        const double offset=std::max(length,previous)+unit*progress-position;
        const float delay=float(slice.reverse ? offset-length+2*position+1 : offset);
        const float edge=float(std::min(position,length-position));
        const float u=std::min(1.f,edge/(rate*.001f*detail(3)));
        const float fade=u*u*(3-2*u);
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
        texture.prepare(type);
        reset();
    }
    void reset() {
        source.clear(); echo.clear(); room.clear();
        shifter.reset(); t=clock=phase=flutterPhase=0; first=true; elapsed=hold=0;
        taps={}; slice={};
        glassTone={}; color={}; band={}; tone={}; lowpass={}; held={}; bass={}; treble={}; envelope=textureEnvelope=0;
        texture.reset(type,rate);
    }
    // beatPosition is in quarter notes. A negative value means a free-running clock.
    void process(const float* const* inputs,float* const* outputs,uint32_t frames,
                 const Values& target,double bpm,double beatPosition=-1) {
        const double beat=rate*60./(std::isfinite(bpm) && bpm>=30 && bpm<=500 ? bpm : 120.);
        if(beatPosition>=0 && std::isfinite(beatPosition)) clock=std::fmod(beatPosition,16.);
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
                // A clear first attack followed by a high, octave-up
                // reflection. Keep the octave out of the feedback loop.
                const auto glass=shifter.read(source,rate,2.f,.058f*rate,.006f*rate,.011f*rate);
                for(int j=0;j<2;++j) {
                    const float bright=in[j]-filter(tone[j],in[j],cutoff(3100));
                    const float chorus=source.tap(j,rate*(.016f+depth*wave(phase+j*spread)));
                    const float drop=taps[j].read(echo,1-j,delay[j],50.f/rate);
                    const float high=glass[j]-filter(color[j],glass[j],cutoff(560));
                    const float upper=filter(glassTone[j],high,cutoff(4150));
                    const float stream=in[j]-filter(band[j],in[j],cutoff(330));
                    send[j]=.82f*stream+.34f*a*upper+feedback*filter(lowpass[j],drop,cutoff(7400));
                    wet[j]=in[j]*(1-.19f*a)+a*(.31f*chorus+.35f*upper)+.85f*b*drop+.65f*c*bright;
                }
                phase=fract(phase+detail(0)/rate);
                echo.push(send);
                auto shimmer=room.process(wet,.43f+.39f*c,cutoff(10600));
                for(int j=0;j<2;++j) wet[j]=.91f*wet[j]+.52f*c*shimmer[j];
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
                const float ratio=std::exp2(detail(1)/12.f);
                const float ghostLag=rate*detail(2)*.001f;
                const auto shadow=shifter.read(source,rate,ratio,span,ghostLag+.017f*rate,ghostLag);
                const bool capture=--hold<=0;
                if(capture) hold=1+int(c*c*rate*.001f*detail(5));
                const float wobble=wave(phase+.13*wave(t*2.73))+.29f*wave(t*3.07);
                phase=fract(phase+detail(3)/rate);
                const float bendLag=detail(4)*.001f+.009f*a*wobble;
                const float quant=std::exp2(15.f-9.f*c);
                for(int j=0;j<2;++j) {
                    const float bent=source.tap(j,rate*bendLag);
                    const float backwards=reverse(1-j,t*5+j*.075,.20f*rate);
                    const float reflection=filter(tone[j],.65f*shadow[1-j]+.62f*backwards,cutoff(3300));
                    const float x=(1-.81f*a)*in[j]+a*.92f*bent+.94f*b*reflection;
                    if(capture) held[j]=std::round(x*quant)/quant;
                    const float coarse=filter(lowpass[j],held[j],cutoff(11200-7100*c));
                    wet[j]=x+c*c*(coarse-x);
                }
                break;
            }
            case Synth: {
                const float gain=1.f+a*a*7.f;
                const float drive=gain*std::exp2(detail(5)/6.0205999f);
                const float depth=detail(4)*.001f*b, feedback=detail(1)*.01f*c;
                const float compensation=.25f/std::pow(gain,.67f);
                const float damping=cutoff(detail(2));
                // Ease into the next beat and open on the offbeat. Keep the
                // quarter-note envelope continuous over the transport wrap.
                const float beatPhase=float(fract(clock));
                const float lift=std::min(1.f,std::min(beatPhase/.57f,(1-beatPhase)/.09f));
                const float pump=1.f-.73f*c*(1-lift*lift*(3-2*lift));
                for(int j=0;j<2;++j) {
                    const float voice=source.tap(j,rate*(.017f+depth*wave(phase+.5*j)));
                    const float second=source.tap(1-j,rate*(.026f+.57f*depth*wave(t*.23-.5*j)));
                    // Midpoint and end-point drive, followed by a [1 2 1] low pass.
                    const float half=std::tanh(.5f*(color[j]+in[j])*drive);
                    const float full=std::tanh(in[j]*drive);
                    const float harmonics=compensation*(held[j]+2*half+full);
                    held[j]=full; color[j]=in[j];
                    const float tap=taps[j].read(echo,1-j,delay[j],50.f/rate);
                    const float repeat=filter(lowpass[j],tap,damping);
                    send[j]=harmonics-filter(band[j],harmonics,cutoff(200))+feedback*repeat;
                    const float wide=b*(.48f*voice+.25f*second);
                    wet[j]=pump*((.97f-.21f*b)*harmonics+wide+.84f*c*repeat);
                }
                phase=fract(phase+detail(3)/rate);
                echo.push(send);
                break;
            }
            case Breaks: wet=slices(in,a,b,c,beat); break;
            case Vapor: {
                const float ratio=std::exp2(detail(1)/1200.f-a);
                const float span=rate*.001f*detail(0);
                const float wow=detail(3)*.001f*wave(phase);
                const float saturation=1+.01f*detail(5)*c;
                const float lag=rate*(.008f+b*(wow+.00022f*wave(flutterPhase)));
                const auto tape=shifter.read(source,rate,ratio,span,lag,lag);
                for(int j=0;j<2;++j) {
                    const float soft=filter(tone[j],tape[j],cutoff(1550+11300*(1-c)*(1-c)));
                    const float body=filter(color[j],soft,cutoff(390));
                    wet[j]=std::tanh((soft+.19f*c*body)*saturation)*(1-.35f*c);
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
            const Stereo layer=smooth[TextureLevel]>0.f ? texture.next(textureEnvelope,fract(clock*.25)*4.) : Stereo{};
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
            clock+=1./beat; if(clock>=16.) clock-=16.;
            ++elapsed;
        }
    }
};
}
