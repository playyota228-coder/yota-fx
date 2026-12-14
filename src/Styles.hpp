#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace yota {
enum Style { Aero, Dream, Weird, Synth, Breaks, Vapor, count };
enum Param { A, B, C, Mix, Output, Bypass, LowCut, HighCut, StereoWidth, Duck, Release, TextureLevel, D1, D2, D3, D4, D5, D6, params };
inline constexpr int presetCount = 8;
using Values = std::array<float, params>;
struct Preset { const char* name; Values value; };
struct Spec {
    const char *title, *tag, *art;
    uint32_t accent, secondary, surface;
    const char* controls[3];
    Preset presets[presetCount];
};
// Each row starts with the three style controls, mix, output and bypass,
// followed by low cut (Hz), high cut (Hz), stereo (%), duck (%) release (ms), and texture (%).
inline constexpr Spec specs[] = {
    {"Frutiger Aero", "AQUATIC CHORUS", "aero", 0x53edff, 0xa6f97c, 0x173b48,
     {"Glass", "Ripple", "Air"},
     {{"Blue Lagoon",    {58, 55, 49, 65,  0, 0,   0, 20000, 100,  0, 250, 24, 50, 50, 50, 50, 50, 50}},
      {"Glass Menu",     {26, 36, 82, 44,  0, 0, 140, 18000, 118, 14, 105, 8, 50, 50, 50, 50, 50, 50}},
      {"Underwater",     {89, 79, 63, 85, -1, 0,  45,  3500, 114,  6, 460, 36, 50, 50, 50, 50, 50, 50}},
      {"Bubble Trail",   {18, 99, 58, 78, -1, 0, 290, 12500, 145, 34, 115, 70, 50, 50, 50, 50, 50, 50}},
      {"Crystal Keys",   {74,  9, 88, 52, -1, 0, 120, 19000, 134, 10, 165, 0, 50, 50, 50, 50, 50, 50}},
      {"Deep Current",   {92, 24, 12, 91,  0, 0,  32,  2400,  76,  4, 560, 12, 50, 50, 50, 50, 50, 50}},
      {"Rain on Glass",  {33, 84, 97, 59, -1, 0, 560, 16500, 161, 52,  95, 56, 50, 50, 50, 50, 50, 50}},
      {"Open Water",     {98, 48, 70, 76, -2, 0,  95, 15500, 172, 18, 280, 20, 50, 50, 50, 50, 50, 50}}}},
    {"Dreamcore", "DIFFUSE REVERB", "dream", 0xffb9e0, 0xc4b4ff, 0x413749,
     {"Haze", "Drift", "Bloom"},
     {{"Half Awake",     {58, 49, 72, 68,  0, 0,   0, 20000, 100,  0, 250, 19, 50, 50, 50, 50, 50, 50}},
      {"Soft Focus",     {39, 31, 46, 49,  0, 0,  90, 12800, 111, 14, 190, 10, 50, 50, 50, 50, 50, 50}},
      {"Endless Hall",   {76, 72, 93, 86, -1, 0, 180,  7600, 148, 20, 510, 42, 50, 50, 50, 50, 50, 50}},
      {"Still Chapel",   {14,  4, 96, 74, -1, 0, 220, 14500, 158, 36, 360, 0, 50, 50, 50, 50, 50, 50}},
      {"Sleep Talk",     {63, 16, 68, 48,  0, 0, 320,  5400, 104, 76, 175, 14, 50, 50, 50, 50, 50, 50}},
      {"Falling Asleep", {97, 87, 82, 94,  0, 0,  55,  2350,  82,  7, 830, 33, 50, 50, 50, 50, 50, 50}},
      {"Bent Music Box", {28, 99, 37, 76,  0, 0, 410,  8900, 121, 12, 145, 24, 50, 50, 50, 50, 50, 50}},
      {"Afterglow",      {42, 21,100, 91, -2, 0, 150, 11000, 172, 47, 640, 48, 50, 50, 50, 50, 50, 50}}}},
    {"Weirdcore", "UNSTABLE PITCH", "weird", 0xc4fb5c, 0x9bbaff, 0x2e3939,
     {"Bend", "Ghost", "Pixels"},
     {{"False Memory",   {52, 58, 44, 70,  0, 0,   0, 20000, 100,  0, 250, 13, 50, 50, 50, 50, 50, 50}},
      {"Odd Reflection", {34, 73, 17, 58,  0, 0, 100, 14600, 137, 12, 270, 5, 50, 50, 50, 50, 50, 50}},
      {"Lost Signal",    {84, 46, 92, 87, -1, 0, 240,  7100,  72,  8, 120, 45, 50, 50, 50, 50, 50, 50}},
      {"Rubber Floor",   {99,  0,  0, 87,  0, 0,  55, 15000, 105,  4, 340, 0, 50, 50, 50, 50, 50, 50}},
      {"Second Voice",   { 8, 98,  5, 82, -1, 0, 145, 11000, 154, 33, 195, 12, 50, 50, 50, 50, 50, 50}},
      {"Pocket TV",      { 5,  8,100, 96,  0, 0, 590,  3650,   0,  0,  90, 52, 50, 50, 50, 50, 50, 50}},
      {"Empty Arcade",   {19, 81, 78, 67, -1, 0, 350,  9600, 168, 53, 150, 37, 50, 50, 50, 50, 50, 50}},
      {"Hall of Mirrors", {93, 92, 23, 90, -2, 0, 110,  6300, 141, 21, 440, 22, 50, 50, 50, 50, 50, 50}}}},
    {"Synthwave", "ANALOG ECHO", "synth", 0xff7dc7, 0x71d8ff, 0x38294b,
     {"Drive", "Width", "Echo"},
     {{"Night Drive",    {47, 71, 56, 68,  0, 0,   0, 20000, 100,  0, 250, 17, 50, 50, 50, 50, 50, 50}},
      {"Street Lights",  {24, 55, 31, 54,  0, 0,  85, 15500, 117, 18, 160, 8, 50, 50, 50, 50, 50, 50}},
      {"Redline",        {87, 84, 72, 79, -2, 0, 120, 10900, 130, 15, 240, 31, 50, 50, 50, 50, 50, 50}},
      {"Turbo Bass",     {93,  5,  0, 63, -3, 0,  28,  5900,  18,  0, 130, 0, 50, 50, 50, 50, 50, 50}},
      {"Neon Arp",       {28, 37, 95, 75, -2, 0, 235, 12000, 146, 46, 165, 42, 50, 50, 50, 50, 50, 50}},
      {"Skyline Pad",    {16,100, 14, 84, -1, 0,  95, 16700, 171,  6, 570, 18, 50, 50, 50, 50, 50, 50}},
      {"Chrome Snare",   {68, 17, 42, 46, -1, 0, 280, 14100,  96, 41,  85, 13, 50, 50, 50, 50, 50, 50}},
      {"Tunnel Lights",  {66, 75,100, 85, -3, 0, 165,  4500, 155, 57, 320, 34, 50, 50, 50, 50, 50, 50}}}},
    {"Breakcore", "BEAT SLICER", "breaks", 0xff695b, 0xe4e9ee, 0x393335,
     {"Chop", "Repeat", "Reverse"},
     {{"Cut Up",         {69, 60, 35, 88,  0, 0,   0, 20000, 100,  0, 250, 16, 50, 50, 50, 50, 50, 50}},
      {"Loose Cuts",     {38, 22,  8, 78,  0, 0,  45, 16500, 106,  6, 120, 0, 50, 50, 50, 50, 50, 50}},
      {"Overload",       {99, 94, 68, 96, -1, 0, 105, 13500, 124,  0,  70, 50, 50, 50, 50, 50, 50, 50}},
      {"Ghost Notes",    {23, 58,  0, 48,  0, 0, 270, 11000, 120, 37,  80, 36, 50, 50, 50, 50, 50, 50}},
      {"Snare Drill",    {82, 88,  0, 93, -1, 0, 145, 15000,  87,  5,  60, 9, 50, 50, 50, 50, 50, 50}},
      {"Reverse Rush",   {87,  8,100, 91,  0, 0,  65, 12500, 143,  8, 155, 24, 50, 50, 50, 50, 50, 50}},
      {"Shuffled Deck",  {96, 18,  0,100,  0, 0,  30, 18000,  99,  0, 110, 0, 50, 50, 50, 50, 50, 50}},
      {"Shattered Hats", {56, 97, 88, 73, -1, 0, 940, 17800, 163, 21,  55, 60, 50, 50, 50, 50, 50, 50}}}},
    {"Vaporwave", "TAPE PITCH", "vapor", 0x65f2d4, 0xff99cc, 0x33324b,
     {"Pitch", "Flutter", "Dust"},
     {{"Poolside",       {46, 41, 58, 82,  0, 0,   0, 20000, 100,  0, 250, 27, 50, 50, 50, 50, 50, 50}},
      {"Tape Room",      {19, 78, 72, 72,  0, 0,  75,  8250,  81, 10, 285, 42, 50, 50, 50, 50, 50, 50}},
      {"After Hours",    {100,36, 83, 94,  0, 0,  40,  5700, 115,  4, 480, 33, 50, 50, 50, 50, 50, 50}},
      {"Clean Octave",   {100, 0,  8,100,  0, 0,  28, 17800,  97,  0, 190, 0, 50, 50, 50, 50, 50, 50}},
      {"Worn Cassette",  { 0, 88, 95, 91, -1, 0, 160,  4600,  68,  2, 380, 65, 50, 50, 50, 50, 50, 50}},
      {"Mall Radio",     { 0, 21, 48, 97,  0, 0, 480,  3650,   0,  0, 125, 46, 50, 50, 50, 50, 50, 50}},
      {"Velvet Fifth",   {58.3333f, 9, 33, 56, -1, 0, 130, 11000, 154, 25, 310, 16, 50, 50, 50, 50, 50, 50}},
      {"Faded Polaroid", {25, 57, 66,100, -1, 0,  65,  7100, 126, 13, 445, 30, 50, 50, 50, 50, 50, 50}}}}
};
static_assert(sizeof(specs)/sizeof(Spec)==count);
struct ParamInfo { const char* name; float minValue, maxValue; };
inline constexpr ParamInfo paramInfo[] = {
    {"", 0, 100}, {"", 0, 100}, {"", 0, 100},
    {"Mix", 0, 100}, {"Output", -18, 6}, {"Bypass", 0, 1},
    {"Low Cut", 0, 1000}, {"High Cut", 1000, 20000},
    {"Stereo", 0, 200}, {"Duck", 0, 100}, {"Release", 40, 1000}, {"Texture", 0, 100},
    {"D1",0,100}, {"D2",0,100}, {"D3",0,100}, {"D4",0,100}, {"D5",0,100}, {"D6",0,100}
};
static_assert(sizeof(paramInfo)/sizeof(ParamInfo)==params);
inline constexpr const char* label(const Spec& s, int i) {
    return i < Mix ? s.controls[i] : paramInfo[i].name;
}
inline constexpr float low(int i)  { return paramInfo[i].minValue; }
inline constexpr float high(int i) { return paramInfo[i].maxValue; }
inline float limit(int i,float v) {return std::clamp(std::isfinite(v) ? v : 0.f, low(i),high(i));}
}
