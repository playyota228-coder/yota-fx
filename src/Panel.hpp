#pragma once
#include "Styles.hpp"
#include <memory>
namespace yota {
constexpr int width=660, height=396;
constexpr int centers[]={56,163,270,377,496,603};
constexpr int pages[3][6]={{A,B,C,TextureLevel,Mix,Output},{LowCut,HighCut,StereoWidth,TextureLevel,Duck,Release},{D1,D2,D3,D4,D5,D6}};
enum Button { Prev=params, Next, Presets, MainPage, ShapePage, DetailPage, SlotA, SlotB, Clicks };
int hit(float x,float y,int page);
inline bool knobParam(int i) {return i>=0 && i<params && i!=Bypass;}

class Panel {
    struct Data;
    std::unique_ptr<Data> d;
public:
    explicit Panel(Style s, const wchar_t* artPath=nullptr);
    ~Panel();
    void paint(void* dc,int w,int h,const Values& values,int hover,int page,bool slotB,bool clicks);
    bool save(const wchar_t* path,int page=0);
};
}
