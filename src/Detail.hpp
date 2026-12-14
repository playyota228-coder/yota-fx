#pragma once
#include "Styles.hpp"
#include <cstddef>
#include <cstdio>

namespace yota {

struct Detail { const char* name; const char* unit; float lo, hi; };

// Automation is always 0..100, with the original sound at the centre.
// Division is in quarter notes, Grid is the note denominator.
inline constexpr Detail details[count][6] = {
    {{"Rate","Hz",.04f,.80f}, {"Depth","ms",.2f,6}, {"Delay L","ms",12,234},
     {"Delay R","ms",16,336}, {"Feedback","%",0,86}, {"Phase","%",0,72}},
    {{"Predelay","ms",2,40}, {"Decay","s",.4f,8}, {"Damping","Hz",500,6500},
     {"Rate","Hz",.03f,.51f}, {"Depth","ms",0,16}, {"Early","%",0,46}},
    {{"Grain Size","ms",14,104}, {"Detune","st",-12,12}, {"Ghost Lag","ms",8,98},
     {"Bend Rate","Hz",.06f,1.2f}, {"Bend Lag","ms",20,28}, {"Hold","ms",0,.74f}},
    {{"Division","",.25f,1.5f}, {"Feedback","%",26,88}, {"Damping","Hz",400,9400},
     {"LFO Rate","Hz",.05f,.71f}, {"LFO Depth","ms",.25f,7.75f}, {"Input","dB",-12,12}},
    {{"Grid","",8,32}, {"Pattern","",1,9}, {"Swing","%",-40,40},
     {"Fade","ms",.2f,3}, {"Lookback","",1,7}, {"Pan","%",-100,100}},
    {{"Grain Size","ms",24,160}, {"Fine Tune","ct",-50,50}, {"Wow Rate","Hz",.04f,.88f},
     {"Wow Depth","ms",.2f,7}, {"Flut Rate","Hz",.6f,9.6f}, {"Saturation","%",0,174}}
};

inline float plain(Style style, int knob, float percent) {
    const float fraction = std::clamp(std::isfinite(percent) ? percent : 50.f, 0.f, 100.f) * .01f;
    if (style == Synth && knob == 0) {
        constexpr float beats[]{.25f,.5f,.75f,1.f,1.5f};
        return beats[int(fraction * 4 + .5f)];
    }
    if (style == Breaks && knob == 0)
        return float(8 << int(fraction * 2 + .5f));
    const Detail& d = details[style][knob];
    const float value = d.lo + (d.hi - d.lo) * fraction;
    return style == Breaks && (knob == 1 || knob == 4) ? std::round(value) : value;
}

inline void detailDisplay(char* target, std::size_t length, Style style, int knob, float percent) {
    const Detail& d = details[style][knob];
    const float value = plain(style, knob, percent);
    if (style == Synth && knob == 0) {
        const char* division = value == .25f ? "1/16" : value == .5f ? "1/8" :
                               value == .75f ? "3/16" : value == 1.f ? "1/4" : "3/8";
        std::snprintf(target, length, "%s", division);
    } else if (style == Breaks && knob == 0) {
        std::snprintf(target, length, "1/%d", int(value));
    } else {
        const int decimals = !*d.unit ? 0 : d.hi <= 3.f ? 2 : d.hi <= 12.f ? 1 : 0;
        std::snprintf(target, length, "%.*f%s", decimals, value, d.unit);
    }
}
}
