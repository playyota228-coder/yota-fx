#include "Panel.hpp"
#include "Detail.hpp"
#include <filesystem>
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <cstdio>
#include <string>
#include <cstring>

namespace yota {
using namespace Gdiplus;
int hit(float x,float y,int page) {
    if(y<42) {
        if(x>554) return Bypass;
        if(x>=132 && x<=194) return Clicks;
        if(x>=478 && x<546) return x<512?SlotA:SlotB;
        if(x>=204 && x<236) return Prev;
        if(x>=424 && x<=456) return Next;
        if(x>=236 && x<424) return Presets;
    }
    if(y>=168 && y<=206 && x>=29 && x<269) return MainPage+int((x-29)/80);
    if(y>220 && y<=height) {
        for(int i=0;i<6;++i) if(std::abs(x-centers[i])<=52) return pages[page][i];
    }
    return -1;
}
namespace {
Color rgb(uint32_t c, BYTE alpha=255) { return Color(alpha, BYTE(c>>16), BYTE(c>>8), BYTE(c)); }
void box(Graphics& g,float x,float y,float w,float h,Color color,float radius=0) {
    SolidBrush b(color);
    if(radius<=0) {g.FillRectangle(&b,x,y,w,h);return;}
    GraphicsPath p;
    const float d=2*radius;
    p.AddArc(x,y,d,d,180,90); p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90); p.AddArc(x,y+h-d,d,d,90,90);
    p.CloseFigure(); g.FillPath(&b,&p);
}
void dot(Graphics& g,float x,float y,float r,Color color) {
    SolidBrush b(color);g.FillEllipse(&b,x-r,y-r,r*2,r*2);
}
void line(Graphics& g, Color c,float x0,float y0,float x1,float y1,float weight=1) {
    Pen p(c,weight); p.SetLineCap(LineCapRound,LineCapRound,DashCapFlat);
    g.DrawLine(&p,x0,y0,x1,y1);
}
void arc(Graphics& g,float x,float y,float r,float start,float sweep,Color c,float weight) {
    if(sweep<.01f) return;
    Pen p(c,weight); p.SetLineCap(LineCapRound,LineCapRound,DashCapFlat);
    g.DrawArc(&p,x-r,y-r,2*r,2*r,start,sweep);
}
void text(Graphics& g,const char* label,float x,float y,float size,Color color,
          const wchar_t* face=L"Segoe UI",int style=FontStyleRegular,bool centered=true) {
    Font font(face,size,style,UnitPixel);
    std::wstring w(label,label+std::strlen(label));
    SolidBrush b(color);
    // GenericTypographic in MinGW caches an object past GdiplusShutdown.
    // Use a local format so the next editor can be opened safely.
    StringFormat fmt;
    fmt.SetAlignment(centered?StringAlignmentCenter:StringAlignmentNear);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
    g.DrawString(w.c_str(),-1,&font,PointF(x,y),&fmt,&b);
}
void disc(Graphics& g,float x,float y,float r,uint32_t a,uint32_t b,bool diagonal=false) {
    LinearGradientBrush brush(PointF(diagonal?x-r:x,y-r),PointF(diagonal?x+r:x,y+r),rgb(a),rgb(b));
    g.FillEllipse(&brush,x-r,y-r,2*r,2*r);
}
constexpr wchar_t ui[]=L"Segoe UI";
struct Finish { uint32_t light, body, shadow; float radius; };
constexpr Finish skin[]{
    {0x07bade,0x006c9d,0x002f55,12},
    {0xfa98d2,0x914b9e,0x472077,12},
    {0x97ca2b,0x2533a7,0x050835,3},
    {0xe11da3,0x57078a,0x16053a,5},
    {0xe03013,0x740b0c,0x1f0207,0},
    {0xf77bcc,0xaf51ab,0x30247e,3}
};
void key(Graphics& g,Style style,float x,float y,float w,float h,const char* name,bool active,bool hot,float size=11) {
    const auto& s=specs[style];
    const auto& f=skin[style];
    const float r=std::min(h*.47f,f.radius);
    box(g,x,y+2,w,h,rgb(0x080322,175),r);
    box(g,x,y,w,h,rgb(active?s.accent:0xffffff,hot?255:151),r);
    box(g,x+1,y+1,w-2,h-2,rgb(active?s.accent:f.shadow,250),std::max(0.f,r-1));
    if(style!=Breaks) box(g,x+2,y+1,w-4,h*.43f,rgb(0xffffff,hot?90:47),r*.46f);
    text(g,name,x+w*.5f,y+h*.5f-.3f,size,rgb(active?0x0b0a23:0xffffff),ui,FontStyleBold);
}
void indicator(Graphics& g,float x,float y,float norm,uint32_t c,bool hover,Style style) {
    constexpr float start=136.f, sweep=268.f;
    const float a=(start+norm*sweep)*.01745329252f, dx=std::cos(a),dy=std::sin(a);
    arc(g,x,y,46,start,sweep*norm,rgb(c,hover?152:59),8);
    if(style==Breaks || style==Synth) {
        for(int i=0;i<27;++i)
            arc(g,x,y,46,start+i*9.96f,6.f,rgb(c,i<norm*27?255:68),3.5f);
    } else arc(g,x,y,46,start,sweep*norm,rgb(c),3.4f);
    // Rotate the inlay and LED independently from the fixed studio lighting.
    float cy=y-6;
    line(g,rgb(0x080420,222),x+21*dx,cy+19*dy,x+32*dx,cy+28*dy,5);
    line(g,rgb(0xffffff),x+21*dx,cy+19*dy,x+32*dx,cy+28*dy,2.3f);
    dot(g,x+46*dx,y+46*dy,4.6f,rgb(0x09071b));
    dot(g,x+46*dx,y+46*dy,3.6f,rgb(c));
    dot(g,x+46*dx,y+46*dy,1.8f,rgb(0xffffff));
}
}
struct Panel::Data {
    const Style style;
    ULONG_PTR token=0;
    IStream* streams[2]{};
    std::unique_ptr<Bitmap> art,dial,base;
    explicit Data(Style s,const wchar_t* path):style(s) {
        GdiplusStartupInput input;
        if(GdiplusStartup(&token,&input,nullptr)!=Ok) return;
        if(path) {
            std::filesystem::path file(path);
            art.reset(Bitmap::FromFile(path));
            dial.reset(Bitmap::FromFile((file.parent_path()/(L"knob-"+file.filename().wstring())).c_str()));
        } else {
            static const int anchor=0;
            HMODULE module=nullptr;
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&anchor),&module);
            for(int k=0;k<2;++k){
                HRSRC res=FindResourceW(module,MAKEINTRESOURCEW(101+k),MAKEINTRESOURCEW(10));
                if(!res) continue;
                auto bytes=static_cast<const BYTE*>(LockResource(LoadResource(module,res)));
                if(bytes) streams[k]=SHCreateMemStream(bytes,SizeofResource(module,res));
                if(streams[k]) (k?dial:art).reset(Bitmap::FromStream(streams[k]));
            }
        }
        if(art && art->GetLastStatus()!=Ok) art.reset();
        if(dial && dial->GetLastStatus()!=Ok) dial.reset();
    }
    ~Data(){
        base.reset(); art.reset(); dial.reset();
        for(auto stream:streams) if(stream) stream->Release();
        if(token) GdiplusShutdown(token);
    }
    void background(int w,int h) {
        base=std::make_unique<Bitmap>(w,h,PixelFormat32bppPARGB);
        Graphics g(base.get());
        g.Clear(rgb(0x232a30)); g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.ScaleTransform(w/float(width),h/float(height));
        const auto& s=specs[style];
        const auto& f=skin[style];
        if(art) g.DrawImage(art.get(),RectF(0,42,width,181),0,64,2172,596,UnitPixel);
        LinearGradientBrush shade(PointF(0,0),PointF(455,0),rgb(0x050c18,222),rgb(0x050b16,0));
        g.FillRectangle(&shade,0,42,454,181);
        // The header and the two control wells share one grid across all six skins.
        LinearGradientBrush toolbar(PointF(0,0),PointF(0,42),rgb(f.body),rgb(f.shadow));
        g.FillRectangle(&toolbar,0,0,width,42);
        line(g,rgb(0xffffff,42),0,.5f,width,.5f);
        for(int i=0;i<5;++i) {
            const float k[]={4,9,6,11,4};
            line(g,rgb(i==3?s.secondary:s.accent),19+i*5,21-k[i],19+i*5,21+k[i],3.f);
        }
        text(g,"YOTA",52,20.5f,16,rgb(0xf0f6fb),ui,FontStyleBold,false);
        text(g,"FX",101,20.5f,16,rgb(s.accent),ui,FontStyleBold,false);
        const float rounding=style==Breaks?0.f:style==Vapor?2.f:style==Synth?5.f:14.f;
        box(g,204,6,252,30,rgb(s.accent,165),rounding);
        box(g,205,7,250,28,rgb(f.shadow),std::max(0.f,rounding-1));
        if(style==Aero) box(g,210,8,240,12,rgb(0xa0eaff,45),6);
        for(int x:{236,424}) line(g,rgb(0xffffff,31),float(x),11,float(x),30);
        char serial[32];
        std::snprintf(serial,sizeof(serial),"0%d    /    %s",int(style)+1,s.tag);
        text(g,serial,28,83,13,rgb(s.accent),ui,FontStyleBold,false);
        const wchar_t* face=style==Dream ? L"Georgia" : style==Breaks ? L"Impact" : L"Segoe UI";
        const int titleStyle=style==Dream?FontStyleItalic:style==Breaks?FontStyleRegular:
                       (style==Synth||style==Aero)?FontStyleBold|FontStyleItalic:FontStyleBold;
        text(g,s.title,27,126,46,rgb(0x030a10,155),face,titleStyle,false);
        text(g,s.title,26,124,46,rgb(0xffffff),face,titleStyle,false);
        // Let the artwork continue through a translucent, coloured control surface.
        if(art) g.DrawImage(art.get(),RectF(0,221,width,175),0,171,2172,552,UnitPixel);
        LinearGradientBrush deck(PointF(0,220),PointF(0,398),rgb(f.shadow,215),rgb(f.body,166));
        g.FillRectangle(&deck,0,220,width,176);
        line(g,rgb(0x010013,230),0,219,width,219,3);
        line(g,rgb(s.accent,235),0,220,width,220,1.5f);
        line(g,rgb(f.light,155),0,222,width,222,2);
        if(style==Synth) {
            for(int k=-10;k<=10;++k) line(g,rgb(s.accent,85),330+28*k,223,330+86*k,396,1);
            for(float y=4;y<175;y*=1.55f) line(g,rgb(s.secondary,82),0,222+y,width,222+y,1);
        } else if(style==Dream || style==Aero) {
            for(int k=0;k<40;++k) {
                float x=float((k*249)%660),y=float(234+(k*191)%156);
                if(style==Aero) {
                    float r=float(3+k%7);
                    arc(g,x,y,r,0,360,rgb(0xafeaff,80),1);
                    arc(g,x,y,r-1,210,55,rgb(0xffffff,127),1.3f);
                } else {
                    line(g,rgb(0xffdbed,150),x-2,y,x+2,y,1);
                    line(g,rgb(0xfff6d9,190),x,y-3,x,y+3,1);
                }
            }
        } else if(style==Weird) {
            for(int y=224;y<height;y+=4) line(g,rgb(0x001239,48),0,y,width,y,1.5f);
        } else if(style==Breaks) {
            for(int x=0;x<width;x+=16) line(g,rgb(0xff3711,187),x,392,x+6,385,6);
        } else {
            for(int k=0;k<55;++k) box(g,k*12.f,385,12,11,rgb(k%2?0xffd4ef:0x64255a,120));
        }
        line(g,rgb(0x04041b,130),436,236,436,376,2);
        line(g,rgb(s.secondary,138),437,236,437,376,1);
        for(int i=0;i<6;++i) {
            float x=float(centers[i]), y=305;
            for(int d=0;d<7;++d) dot(g,x+1,y+5,49.f-d,rgb(0x030014,24));
            disc(g,x,y,47,f.shadow,f.light);
            dot(g,x,y,44.5f,rgb(0x030516));
            arc(g,x,y,46,136,268,rgb(0x050211,196),4.5f);
            if(dial) g.DrawImage(dial.get(),RectF(x-46,y-46,92,92),0,0,
                                 float(dial->GetWidth()),float(dial->GetHeight()),UnitPixel);
            else disc(g,x,y,38,s.accent,f.body,true);
            box(g,x-37,358,74,25,rgb(s.accent,127),f.radius);
            box(g,x-36,359,72,23,rgb(f.shadow,244),std::max(0.f,f.radius-1));
        }
    }
    void draw(Graphics& g,int w,int h,const Values& v,int hover,int page,bool slotB,bool clicks) {
        if(!base || int(base->GetWidth())!=w || int(base->GetHeight())!=h) background(w,h);
        g.DrawImage(base.get(),0,0,w,h);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(w/float(width),h/float(height));
        const auto& s=specs[style];
        const char* tabs[]={"MAIN","SHAPE","DETAIL"};
        for(int i=0;i<3;++i)
            key(g,style,29+80*i,171,74,29,tabs[i],page==i,hover==MainPage+i,12);
        key(g,style,132,9,61,23,"CLICKS",clicks,hover==Clicks);
        key(g,style,479,9,31,23,"A",!slotB,hover==SlotA,13);
        key(g,style,513,9,31,23,"B",slotB,hover==SlotB,13);
        const char* name="Custom";
        for(auto& p:s.presets) {
            bool equal=true;
            for(int i=0;i<params;++i) if(i!=Bypass && std::abs(v[i]-p.value[i])>.015f) equal=false;
            if(equal) name=p.name;
        }
        text(g,name,330,20.5f,14,rgb(hover==Presets?s.accent:0xeaf3fc),ui,FontStyleBold);
        for(int i:{-1,1}){
            float x=330+i*110.f;
            const bool hot=hover==(i<0?Prev:Next);
            const auto ink=rgb(hot?0xffffff:s.accent);
            if(style==Aero || style==Dream) disc(g,x,21,11,hot?0xaeeeff:s.surface,0x121b2a);
            if(style==Breaks || style==Vapor) box(g,x-11,10,22,22,rgb(s.accent,hot?105:40));
            line(g,ink,x-i*2,16,x+i*2,21,2); line(g,ink,x-i*2,26,x+i*2,21,2);
            if(style==Synth){
                line(g,ink,x-i*8,16,x-i*4,21,2); line(g,ink,x-i*8,26,x-i*4,21,2);
            }
        }
        bool on=v[Bypass]<.5f;
        const Color led=rgb(on?s.accent:0xaeb8be);
        text(g,on?"ACTIVE":"BYPASS",584,20.5f,11,led,ui,FontStyleBold);
        if(style==Breaks || style==Vapor) box(g,617,7,28,28,rgb(skin[style].shadow),style==Vapor?3:0);
        else disc(g,631,21,14,on?skin[style].light:0x303841,skin[style].shadow);
        if(style==Aero) box(g,621,9,20,10,rgb(0xffffff,60),5);
        if(style==Weird || style==Synth || hover==Bypass) arc(g,631,21,14,0,360,led,1);
        arc(g,631,21,7.4f,-49,278,led,2.1f);
        line(g,led,631,12,631,20,2.1f);
        for(int k=0;k<6;++k) {
            int i=pages[page][k];
            const float x=float(centers[k]),norm=(v[i]-low(i))/(high(i)-low(i));
            const auto accent=on?(k<4?s.accent:s.secondary):0xb7bbc5;
            const char* title=i>=D1 ? details[style][i-D1].name : label(s,i);
            text(g,title,x+1,241,14,rgb(0x060324,220),ui,FontStyleBold);
            text(g,title,x,240,14,rgb(0xffffff),ui,FontStyleBold);
            indicator(g,x,305,norm,accent,hover==i,style);
            char value[32]{};
            if(i>=D1) detailDisplay(value,sizeof(value),style,i-D1,v[i]);
            else if(i==LowCut||i==HighCut) {
                if(v[i]<.5f || v[i]>=19999.5f) std::snprintf(value,sizeof(value),"Off");
                else if(v[i]>=1000) std::snprintf(value,sizeof(value),"%.1f kHz",v[i]*.001f);
                else std::snprintf(value,sizeof(value),"%.0f Hz",v[i]);
            } else if(i==Release) std::snprintf(value,sizeof(value),"%.0f ms",v[i]);
            else if(i==Output) std::snprintf(value,sizeof(value),"%.1f dB",std::abs(v[i])<.05f?0.f:v[i]);
            else if(style==Vapor && i==A) std::snprintf(value,sizeof(value),"%.1f st",-12.f*norm);
            else std::snprintf(value,sizeof(value),hover==i?"%.1f%%":"%.0f%%",v[i]);
            text(g,value,x,370,13,rgb(accent),ui,FontStyleBold);
        }
    }
};

Panel::Panel(Style s,const wchar_t* path):d(new Data(s,path)) {}
Panel::~Panel()=default;
void Panel::paint(void* dc,int w,int h,const Values& values,int hover,int page,bool slotB,bool clicks){
    if(w<=0||h<=0||!d->token) return;
    Bitmap frame(w,h,PixelFormat32bppPARGB);
    { Graphics g(&frame); d->draw(g,w,h,values,hover,page,slotB,clicks); }
    Graphics dest(static_cast<HDC>(dc)); dest.DrawImage(&frame,0,0,w,h);
}
bool Panel::save(const wchar_t* path,int page){
    if(!d->art || !d->dial) return false;
    Bitmap frame(792,475,PixelFormat32bppPARGB);
    { Graphics g(&frame); d->draw(g,792,475,specs[d->style].presets[0].value,-1,page,false,false); }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    return frame.Save(path,&png,nullptr)==Ok;
}
}
