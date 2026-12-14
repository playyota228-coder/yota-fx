#include "Panel.hpp"
#include "Detail.hpp"
#include <filesystem>
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <cstdio>
#include <string>
#include <vector>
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
// Material and typography are shared between the selector, meters and controls.
struct Material {
    const wchar_t *face, *legend, *numbers;
    int titleStyle, labelStyle;
    uint32_t top, mid, base, edge, ink, screen, digits, marker, title;
};
constexpr int bi=FontStyleBold|FontStyleItalic;
constexpr Material finish[]{
    {L"Trebuchet MS", L"Trebuchet MS", L"Trebuchet MS",bi,FontStyleBold,
     0xe1fffa,0x50d6f3,0x0288bb,0x005981,0x004873,0x003760,0x8bfff6,0xc3ff3f,0x66edff},
    {L"Georgia",L"Georgia",L"Trebuchet MS",FontStyleItalic,bi,
     0xfff3de,0xe4c1df,0xc58cbc,0x85517c,0x683565,0x593458,0xffe2a5,0xffbb46,0xffaddb},
    {L"Courier New",L"Consolas",L"Consolas",FontStyleBold,FontStyleBold,
     0x322663,0x1c1e4a,0x0e0a2e,0x6557a6,0xd5fc67,0x070725,0xb9ff35,0xff45d3,0xaaff18},
    {L"Arial Black",L"Trebuchet MS",L"Consolas",FontStyleItalic,bi,
     0x552766,0x301555,0x130c31,0xbe4ddb,0x79faff,0x110928,0xff91da,0x50fffa,0xf947a2},
    {L"Impact",L"Impact",L"Consolas",FontStyleRegular,FontStyleRegular,
     0x68261f,0x3d1c1b,0x1d0d0f,0xbb4934,0xffb655,0x180805,0xff8345,0xffcd31,0xff5729},
    {L"Georgia",L"Trebuchet MS",L"Consolas",bi,bi,
     0xffd5e4,0xea99d8,0x9266c3,0x5f439e,0x522178,0x99ffe9,0x3b266d,0x36ffe2,0xff83cf}
};
void bevel(Graphics& g,float x,float y,float w,float h,float radius,Color top,Color bottom) {
    LinearGradientBrush b(PointF(x,y-.5f),PointF(x,y+h+.5f),top,bottom);
    if(radius<=0){g.FillRectangle(&b,x,y,w,h);return;}
    float d=std::min({h,w,2*radius});
    GraphicsPath p;
    p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
    p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);
    p.CloseFigure(); g.FillPath(&b,&p);
}
void emblem(Graphics& g, Style style) {
    const auto& s=specs[style];
    const auto& m=finish[style];
    FontFamily font(m.face);
    std::wstring title(s.title,s.title+std::strlen(s.title));
    GraphicsPath p;
    StringFormat fmt;
    fmt.SetLineAlignment(StringAlignmentCenter);
    p.AddString(title.c_str(),-1,&font,m.titleStyle,style==Synth?41.f:48.f,PointF(24,123),&fmt);
    if(!p.GetPointCount()) {
        text(g,s.title,25,122,44,rgb(m.title),ui,bi,false);
        return;
    }
    RectF bounds; p.GetBounds(&bounds);
    const float y=bounds.Y;
    const float height=bounds.Height;
    const auto shadow=style==Vapor?0x672798:style==Weird?0xdb107c:style==Synth?0x9f0c73:skin[style].shadow;
    auto state=g.Save();
    g.TranslateTransform(2.6f,3.6f);
    Pen rim(rgb(0x030214,160),5);rim.SetLineJoin(LineJoinRound);g.DrawPath(&rim,&p);
    SolidBrush shade(rgb(shadow));g.FillPath(&shade,&p);
    g.Restore(state);
    Pen edge(rgb(style==Dream?0x84537d:skin[style].shadow),2.5f);
    edge.SetLineJoin(LineJoinRound);g.DrawPath(&edge,&p);
    Color pearl=rgb(style==Weird?0xe4ffb8:style==Dream?0xfff3c9:style==Breaks?0xffdf98:0xdcfaff);
    LinearGradientBrush b(PointF(0,y-1),PointF(0,y+height+1),pearl,rgb(m.title));
    if(style==Synth || style==Vapor || style==Aero) {
        Color colors[]={rgb(style==Vapor?0x64ffef:0x60dafa),rgb(0xfff6ed),rgb(m.title),rgb(0xffdfef)};
        float pos[]={0,.48f,.54f,1};
        b.SetInterpolationColors(colors,pos,4);
    }
    g.FillPath(&b,&p);
}
void key(Graphics& g,Style style,float x,float y,float w,float h,const char* name,bool active,bool hot,float size=11) {
    const auto& s=specs[style]; const auto& f=skin[style]; const auto& m=finish[style];
    const float r=std::min(h*.47f,f.radius);
    const auto ink=style==Breaks ? 0xffb655 : style==Dream ? 0xffcfaa : s.accent;
    const auto edge=active?ink:hot?s.secondary:f.light;
    const float lift=active?1:2.4f;
    box(g,x-1,y+lift,w+2,h+1,rgb(0x06021d,205),r+1);
    bevel(g,x,y,w,h,r,rgb(hot?s.secondary:edge),rgb(f.shadow));
    bevel(g,x+1,y+1,w-2,h-2,r-1,rgb(active?ink:hot?f.light:f.body),rgb(active?m.marker:f.shadow));
    if(style==Aero || style==Dream || style==Vapor)
        bevel(g,x+2,y+1,w-4,h*.44f,r*.6f,rgb(0xfff5ee,139),rgb(0xfff5ee,26));
    else line(g,rgb(active?m.screen:m.digits,136),x+4,y+h-3,x+w-4,y+h-3);
    const auto face=style==Weird?m.legend:style==Breaks?L"Trebuchet MS":style==Dream?L"Georgia":L"Trebuchet MS";
    text(g,name,x+w*.5f,y+h*.5f-.4f,size,rgb(active?0x160f32:style==Vapor?0xffdcf3:m.digits),face,FontStyleBold);
}
void jewel(Graphics& g,float x,float y,float dx,float dy,float length,float width,uint32_t color,uint32_t rim) {
    PointF a{x+dx*length,y+dy*length}, b{x-dy*width,y+dx*width};
    PointF c{x-dx*length,y-dy*length}, d{x+dy*width,y-dx*width};
    PointF outline[]{a,b,c,d};
    Pen p(rgb(rim),2.55f);p.SetLineJoin(LineJoinRound);g.DrawPolygon(&p,outline,4);
    SolidBrush gem(rgb(color));g.FillPolygon(&gem,outline,4);
    PointF facet[]{a,b,c};
    SolidBrush reflection(rgb(rim,96));g.FillPolygon(&reflection,facet,3);
}
void indicator(Graphics& g,float x,float y,float norm,uint32_t c,bool hover,Style style) {
    const auto& m=finish[style];
    constexpr float start=136.f, sweep=268.f;
    const float a=(start+norm*sweep)*.01745329252f, dx=std::cos(a),dy=std::sin(a);
    const auto mark=c==0xb7bbc5?c:m.marker;
    arc(g,x,y,46,start,sweep*norm,rgb(c,hover?173:58),6);
    if(style==Breaks || style==Synth || style==Weird) {
        for(int i=0;i<27;++i)
            arc(g,x,y,46,start+i*9.96f,6.f,rgb(c,i<norm*27?255:60),3.2f);
    } else arc(g,x,y,46,start,sweep*norm,rgb(c),3);
    const float cx=x+25*dx, cy=y-5.5f+22*dy;
    const auto rim=skin[style].shadow;
    if (style==Aero) {
        dot(g,cx,cy+1,5.4f,rgb(rim,188));
        disc(g,cx,cy,4.6f,mark,0x13954a,true);
        arc(g,cx,cy,3.2f,197,85,rgb(0xf8ffb6),1.5f);
    } else if (style==Weird || style==Breaks) {
        for(int i:{-1,1}) {
            float u=cx+dx*4, v=cy+dy*4;
            float w=cx-dx*4-i*dy*4,z=cy-dy*4+i*dx*4;
            line(g,rgb(0x140b29),u,v,w,z,5.7f);
            line(g,rgb(mark),u,v,w,z,2.7f);
        }
    } else {
        jewel(g,cx,cy,dx,dy,7,4,mark,rim);
        if(style==Dream) dot(g,cx,cy,1.85f,rgb(0xffefd0));
    }
    // A raised index travels along the outer scale, aligned with the inlay.
    jewel(g,x+46*dx,y+46*dy,dx,dy,4.7f,3.35f,mark,rim);
}
}
struct Panel::Data {
    const Style style;
    ULONG_PTR token=0;
    IStream* streams[2]{};
    std::unique_ptr<Bitmap> art,dial,base;
    struct Frame {
        BITMAPINFO info{};
        std::unique_ptr<Bitmap> bitmap;
        std::vector<BYTE> pixels;
        int hover=-2,page=-1;
        bool slotB=false,clicks=false;
        Values values{};
        void resize(int w,int h) {
            auto& header=info.bmiHeader;
            if(header.biWidth==w && -header.biHeight==h && bitmap) return;
            bitmap.reset();
            header.biWidth=w; header.biHeight=-h; header.biSize=sizeof(header);
            header.biPlanes=1; header.biBitCount=32; header.biCompression=BI_RGB;
            pixels.resize(size_t(w)*h*4);
            bitmap=std::make_unique<Bitmap>(w,h,4*w,PixelFormat32bppPARGB,pixels.data());
            page=-1;
        }
    } frame;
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
        frame.bitmap.reset(); base.reset(); art.reset(); dial.reset();
        for(auto stream:streams) if(stream) stream->Release();
        if(token) GdiplusShutdown(token);
    }
    void background(int w,int h) {
        base=std::make_unique<Bitmap>(w,h,PixelFormat32bppPARGB);
        Graphics g(base.get());
        g.Clear(rgb(0x232a30)); g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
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
        emblem(g,style);
        const auto& m=finish[style];
        // Roll the faceplate down over its front edge. Leave the top and
        // bottom lips unobstructed so the panel reads as a single object.
        bevel(g,0,220,width,82,0,rgb(m.top),rgb(m.mid));
        bevel(g,0,301,width,95,0,rgb(m.mid),rgb(m.base));
        if(style==Aero || style==Dream) {
            for(int k=0;k<3;++k)
                arc(g,160+280*k,627,346+9*k,205,118,rgb(m.top,74),float(3+10*k));
            for(int k=0;k<26;++k) {
                float x=float(5+(k*251)%650),y=float(252+(k*191)%128);
                if(style==Aero) {
                    float r=float(3+k%8);
                    arc(g,x,y,r,0,360,rgb(0x006390,89),1);
                    arc(g,x,y,r-1,210,65,rgb(0xd4fff9,196),1.6f);
                } else jewel(g,x,y,0,1,4,1.5f,0xf8ca72,0xffefd0);
            }
        } else if(style==Weird) {
            for(int y=225;y<height;y+=3) line(g,rgb(0x060728,70),0,y,width,y);
            for(int x=14;x<width;x+=27) line(g,rgb(0x8276fc,48),x,223,x,392);
            for(int x=10;x<width;x+=107) {
                for(int i=0;i<5;++i) box(g,float(x+i*4),387,3,3,rgb(i%2?s.accent:m.marker,156));
            }
        } else if(style==Synth) {
            for(int k=-12;k<=12;++k) line(g,rgb(s.accent,85),330+28*k,223,330+86*k,392);
            for(float y=5;y<175;y*=1.55f) line(g,rgb(s.secondary,85),0,222+y,width,222+y);
        } else if(style==Breaks) {
            for(int k=0;k<1100;++k) {
                float x=float((k*77+k*k)%661),y=float(225+(k*317)%165);
                line(g,rgb((k%3)?0xffc15a:0x000104,23),x,y,x+1+k%9,y-1,.65f);
            }
            for(int x=0;x<width;x+=14) line(g,rgb(0xfb5821,211),x,392,x+5,387,5);
            for(int x:{10,650,436}) for(int y:{237,374}) {
                disc(g,float(x),float(y),5,0x100508,0xdf8064);
                disc(g,float(x),float(y),3.7f,0xad6954,0x422424);
                line(g,rgb(0x1b0e0a),x-2,y+2,x+2,y-2,1.7f);
            }
        } else {
            for(int k=-9;k<width/24+1;++k) {
                line(g,rgb(0x74347a,58),24*k,384,24*k+156,228);
                line(g,rgb(0xffe3ec,138),24*k+1,384,24*k+157,228);
            }
            for(int i=0;i<2;++i) for(int k=0;k<110;++k)
                box(g,k*6.f,384+i*5,6,5,rgb((k+i)%2?0xffd4ef:0x64255a,124));
        }
        bevel(g,0,218,width,9,0,rgb(0x100826),rgb(m.edge));
        bevel(g,0,220,width,4,0,rgb(m.top),rgb(m.edge));
        line(g,rgb(m.top),0,220,width,220,1.5f);
        line(g,rgb(0x150a32,136),0,225,width,225,1.5f);
        line(g,rgb(0x130521,180),0,395,width,395,2);
        line(g,rgb(m.top,148),0,393,width,393);
        // Light runs along the upper bevel and returns as a thin highlight
        // on the floor of each recessed bank.
        const float bankRadius=style==Aero || style==Dream ? 16.f : style==Breaks?2.f:7.f;
        for(int bank=0;bank<2;++bank) {
            const float x=bank?441.f:2.f, w=bank?217.f:430.f;
            const float r=bankRadius;
            GraphicsPath rim;
            auto round=[&](float x0,float y0,float w0,float h0,float radius) {
                const float d=2*radius;
                rim.AddArc(x0,y0,d,d,180,90); rim.AddArc(x0+w0-d,y0,d,d,270,90);
                rim.AddArc(x0+w0-d,y0+h0-d,d,d,0,90); rim.AddArc(x0,y0+h0-d,d,d,90,90);
                rim.CloseFigure();
            };
            round(x,227,w,158,r);
            round(x+1.5f,228.5f,w-3,155,r-1.5f);
            LinearGradientBrush edge(PointF(0,226),PointF(0,386),rgb(m.edge,155),rgb(m.top,188));
            g.FillPath(&edge,&rim);
            bevel(g,x+2,229,w-4,23,r-1,rgb(m.top,114),rgb(m.top,0));
            bevel(g,x+2,353,w-4,30,r-1,rgb(0x1a0837,0),rgb(0x1a0837,55));
        }
        for(int y=253;y<362;y+=8) {
            bevel(g,434,float(y),5,5,2,rgb(0x130426,140),rgb(m.top,174));
            dot(g,436.5f,y+2.2f,1.3f,rgb(m.edge,166));
        }
        for(int i=0;i<6;++i) {
            const float x=float(centers[i]),y=305;
            const auto accent=i<4?s.accent:s.secondary;
            // Counterbore, engraved scale, chromed inner rim and cast shadow.
            for(int k=0;k<8;++k) dot(g,x+1,y+4,50.f-.6f*k,rgb(0x12041c,17));
            disc(g,x,y,50.6f,m.top,m.edge);
            disc(g,x,y,49.5f,m.edge,m.top);
            dot(g,x,y,48.2f,rgb(f.shadow));
            arc(g,x,y,46,136,268,rgb(0x03021d,206),4.5f);
            for(int j=0;j<=20;++j) {
                float a=(136+j*13.4f)*.01745329252f, u=std::cos(a),v=std::sin(a);
                const float end=j%5?50:52;
                line(g,rgb(j%5?m.edge:m.ink,220),x+48*u,y+48*v,x+end*u,y+end*v,j%5?.9f:1.8f);
            }
            disc(g,x,y,43.8f,0x06051a,accent);
            dot(g,x,y,42.5f,rgb(0x08041c));
            if(dial) g.DrawImage(dial.get(),RectF(x-45,y-46,90,90),0,0,
                                 float(dial->GetWidth()),float(dial->GetHeight()),UnitPixel);
            else disc(g,x,y,38,s.accent,f.body,true);
            const float radius=style==Dream?11.f:f.radius;
            bevel(g,x-39,357,78,26,radius,rgb(m.edge),rgb(m.top));
            bevel(g,x-38,358,76,24,radius-1,rgb(0x0c0526),rgb(m.edge));
            bevel(g,x-36.5f,359,73,21.5f,radius-2,rgb(style==Vapor?0x54bcbf:m.screen),rgb(m.screen));
            bevel(g,x-35,360,70,8,radius*.55f,rgb(style==Vapor?0xeaffea:accent,55),rgb(accent,0));
            if(style==Breaks || style==Weird)
                for(int l=0;l<6;++l) line(g,rgb(0x090210,87),x-35,361+3*l,x+35,361+3*l);
            if(style==Dream || style==Vapor) for(float dir:{-1.f,1.f})
                jewel(g,x+dir*44,370,0,1,3.8f,2,m.marker,m.edge);
        }
    }
    void draw(Graphics& g,int w,int h,const Values& v,int hover,int page,bool slotB,bool clicks, const Frame* old=nullptr) {
        if(!base || int(base->GetWidth())!=w || int(base->GetHeight())!=h) background(w,h);
        // Repaint a single dial or section for automation and hover.
        const bool full=!old || old->page!=page || old->values[Bypass]!=v[Bypass];
        const bool top=full || old->values!=v || old->slotB!=slotB || old->clicks!=clicks ||
                       old->hover>=params || hover>=params || old->hover==Bypass || hover==Bypass;
        const bool tabsDirty=full || hover>=MainPage || old->hover>=MainPage;
        auto changed=[&](int i) {
            return full || old->values[i]!=v[i] ||
                   (old->hover!=hover && (old->hover==i || hover==i));
        };
        auto restore=[&](int left,int high,int right,int low) {
            const int x=left*w/width,y=high*h/height;
            int dx=right*w/width-x, dy=low*h/height-y;
            g.DrawImage(base.get(),Rect(x,y,dx,dy),x,y,dx,dy,UnitPixel);
        };
        g.SetCompositingMode(CompositingModeSourceCopy);
        if(full) g.DrawImage(base.get(),0,0,w,h);
        else {
            if(top) restore(0,0,width,42);
            if(tabsDirty) restore(20,165,276,209);
            for(int i=0;i<6;++i) if(changed(pages[page][i]))
                restore(centers[i]-53,227,centers[i]+53,384);
        }
        g.SetCompositingMode(CompositingModeSourceOver);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        g.ScaleTransform(w/float(width),h/float(height));
        const auto& s=specs[style];
        const auto& m=finish[style];
        const bool on=v[Bypass]<.5f;
        const char* tabs[]={"MAIN","SHAPE","DETAIL"};
        if(tabsDirty) for(int i=0;i<3;++i)
            key(g,style,29+80*i,171,74,29,tabs[i],page==i,hover==MainPage+i,12);
        if(top) {
            key(g,style,132,9,61,23,"CLICKS",clicks,hover==Clicks);
            key(g,style,479,9,31,23,"A",!slotB,hover==SlotA,13);
            key(g,style,513,9,31,23,"B",slotB,hover==SlotB,13);
            const char* name="Custom";
            for(auto& p:s.presets) {
                bool equal=true;
                for(int i=0;i<params;++i) if(i!=Bypass && std::abs(v[i]-p.value[i])>.015f) equal=false;
                if(equal) name=p.name;
            }
            text(g,name,330,20.5f,14,rgb(hover==Presets?s.secondary:style==Vapor?s.accent:m.digits),style==Breaks?ui:m.legend,FontStyleBold);
            for(int i:{-1,1}){
                float x=330+i*110.f;
                const bool hot=hover==(i<0?Prev:Next);
                float r=style==Breaks?0.f:style==Aero || style==Dream?11.f:3.f;
                bevel(g,x-11,10,22,22,r,rgb(hot?s.secondary:skin[style].light),rgb(skin[style].shadow));
                const auto ink=rgb(hot?m.marker:style==Vapor?s.accent:m.digits);
                const int count=style==Synth || style==Breaks ? 2:1;
                for(int k=0;k<count;++k) {
                    const float at=x+(count==2?3-6*k:0);
                    for(int side:{-1,1}) {
                        line(g,rgb(0x130729,196),at-i*2,22+side*5,at+i*2,22,3.6f);
                        line(g,ink,at-i*2,21+side*5,at+i*2,21,2.5f);
                    }
                }
            }
            const Color led=rgb(on?s.accent:0xaeb8be);
            text(g,on?"ACTIVE":"BYPASS",584,20.5f,11,led,ui,FontStyleBold);
            if(style==Breaks || style==Vapor) box(g,617,7,28,28,rgb(skin[style].shadow),style==Vapor?3:0);
            else disc(g,631,21,14,on?skin[style].light:0x303841,skin[style].shadow);
            if(style==Aero) box(g,621,9,20,10,rgb(0xffffff,60),5);
            if(style==Weird || style==Synth || hover==Bypass) arc(g,631,21,14,0,360,led,1);
            arc(g,631,21,7.4f,-49,278,led,2.1f);
            line(g,led,631,12,631,20,2.1f);
        }
        for(int k=0;k<6;++k) {
            int i=pages[page][k];
            if(!changed(i)) continue;
            const float x=float(centers[k]),norm=(v[i]-low(i))/(high(i)-low(i));
            const auto accent=on?(k<4?s.accent:style==Breaks?m.marker:s.secondary):0xb7bbc5;
            const char* title=i>=D1 ? details[style][i-D1].name : label(s,i);
            float sz=style==Breaks ? 16:style==Dream?13.4f:14.5f;
            if(style==Weird) {
                const float w=std::min(94.f,17+float(std::strlen(title))*8.f);
                box(g,x-w/2+2,234,w,17,rgb(0xb31373,192));
                box(g,x-w/2,232,w,17,rgb(m.ink));
                text(g,title,x,240,sz,rgb(0x1f0e40),m.legend,m.labelStyle);
            } else {
                const bool dark=style==Synth || style==Breaks;
                text(g,title,x,241.4f,sz,rgb(dark?0x140423:0xfff9ed,172),m.legend,m.labelStyle);
                text(g,title,x,240,sz,rgb(hover==i?(dark?s.accent:m.edge):m.ink),m.legend,m.labelStyle);
            }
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
            text(g,value,x,369.5f,style==Dream?13.f:14,rgb(hover==i && style!=Vapor?s.secondary:m.digits),m.numbers,FontStyleBold);
        }
    }
};

Panel::Panel(Style s,const wchar_t* path):d(new Data(s,path)) {}
Panel::~Panel()=default;
void Panel::paint(void* dc,int w,int h,const Values& values,int hover,int page,bool slotB,bool clicks){
    if(w<=0||h<=0||!d->token) return;
    auto& frame=d->frame;
    frame.resize(w,h);
    if(page!=frame.page || values!=frame.values || hover!=frame.hover ||
       slotB!=frame.slotB || clicks!=frame.clicks) {
        Graphics g(frame.bitmap.get());
        d->draw(g,w,h,values,hover,page,slotB,clicks,&frame);
        frame.page=page; frame.values=values; frame.hover=hover;
        frame.slotB=slotB; frame.clicks=clicks;
    }
    // Repositioning in a host produces paint messages with no UI changes.
    // Copy only exposed scanlines and leave the cached instrument intact.
    auto dest=static_cast<HDC>(dc);
    RECT clip{};
    if(GetClipBox(dest,&clip)==NULLREGION) return;
    const int top=std::max(0,int(clip.top)),bottom=std::min(h,int(clip.bottom));
    if(bottom<=top) return;
    auto info=frame.info;
    info.bmiHeader.biHeight=top-bottom;
    SetDIBitsToDevice(dest,0,top,w,bottom-top,0,0,0,bottom-top,
                      frame.pixels.data()+size_t(top)*w*4,&info,DIB_RGB_COLORS);
}
bool Panel::save(const wchar_t* path,int page){
    if(!d->art || !d->dial) return false;
    Bitmap frame(792,475,PixelFormat32bppPARGB);
    { Graphics g(&frame); d->draw(g,792,475,specs[d->style].presets[0].value,-1,page,false,false); }
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    return frame.Save(path,&png,nullptr)==Ok;
}
}
