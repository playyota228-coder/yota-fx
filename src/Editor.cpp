#include "DistrhoUI.hpp"
#include "Window.hpp"
#include "Panel.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include "Clicks.hpp"

START_NAMESPACE_DISTRHO

class Editor final : public UI {
    static constexpr auto& spec=yota::specs[YOTA_INDEX];
    yota::Panel panel{yota::Style(YOTA_INDEX)};
    yota::Values values=spec.presets[0].value;
    HWND child=nullptr;
    int hover=-1, drag=-1, lastY=0, preset=0;
    float factor=1;
    int page=0;
    yota::ClickPlayer clicks;
    bool clicksLit=false;
    bool tracking=false, slotB=false, haveOther=false;
    yota::Values other{};
    int otherPreset=0;

    void redraw() { if(child) InvalidateRect(child,nullptr,FALSE); }
    void change(int i,float x) {
        values[i]=yota::limit(i,x);
        setParameterValue(i,values[i]);
        redraw();
    }
    void single(int i,float value) {
        editParameter(i,true); change(i,value); editParameter(i,false);
    }
    void choose(int index) {
        preset=index;
        apply(spec.presets[index].value);
    }
    void apply(const yota::Values& snapshot) {
        for(int i=0;i<yota::params;++i) if(i!=yota::Bypass) single(i,snapshot[i]);
    }
    void compare(bool next) {
        if(slotB==next) return;
        auto current=values;
        if(haveOther) {std::swap(preset,otherPreset); apply(other);}
        else otherPreset=preset;
        other=current; haveOther=true; slotB=next; redraw();
    }
    void finish() {
        if(drag>=0) {
            const int old=drag; drag=-1; editParameter(old,false);
            if(GetCapture()==child) ReleaseCapture();
            redraw();
        }
    }
    int target(LPARAM lp) const {
        return yota::hit(GET_X_LPARAM(lp)/factor, GET_Y_LPARAM(lp)/factor,page);
    }
    void menu(POINT p) {
        HMENU list=CreatePopupMenu();
        if(!list) return;
        for(int i=0;i<yota::presetCount;++i) AppendMenuA(list,MF_STRING,i+1,spec.presets[i].name);
        ClientToScreen(child,&p);
        const auto result=TrackPopupMenu(list,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,child,nullptr);
        DestroyMenu(list);
        if(result>=1 && result<=yota::presetCount) choose(result-1);
    }
    static LRESULT CALLBACK dispatch(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data) {
        auto* self=reinterpret_cast<Editor*>(data);
        if(msg==WM_NCDESTROY) {
            RemoveWindowSubclass(hwnd,dispatch,id); self->child=nullptr;
            return DefSubclassProc(hwnd,msg,wp,lp);
        }
        return self->message(hwnd,msg,wp,lp);
    }
    LRESULT message(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        switch(msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{}; RECT r{};
            HDC dc=BeginPaint(hwnd,&ps); GetClientRect(hwnd,&r);
            panel.paint(dc,r.right,r.bottom,values,drag>=0?drag:hover,page,slotB,clicks.enabled());
            EndPaint(hwnd,&ps); return 0;
        }
        case WM_LBUTTONDOWN: {
            const int i=target(lp);
            if(i==yota::Clicks) {clicks.toggle(); redraw();}
            if(i>=0) clicks.tick(yota::Style(YOTA_INDEX),!yota::knobParam(i));
            if(i==yota::Bypass) single(i,values[i]>.5f?0.f:1.f);
            else if(i==yota::Next || i==yota::Prev)
                choose((preset+yota::presetCount+(i==yota::Next?1:-1))%yota::presetCount);
            else if(i>=yota::MainPage && i<=yota::DetailPage) { page=i-yota::MainPage; redraw(); }
            else if(i==yota::SlotA || i==yota::SlotB) compare(i==yota::SlotB);
            else if(i==yota::Presets) menu({LONG(211*factor),LONG(39*factor)});
            else if(yota::knobParam(i)) {
                drag=i; lastY=GET_Y_LPARAM(lp); SetCapture(hwnd);
                editParameter(i,true); redraw();
            }
            return 0;
        }
        case WM_LBUTTONUP: case WM_CANCELMODE: case WM_CAPTURECHANGED: finish(); return 0;
        case WM_LBUTTONDBLCLK: case WM_RBUTTONDOWN: {
            int i=target(lp);
            if(yota::knobParam(i)) {clicks.tick(yota::Style(YOTA_INDEX),true); finish(); single(i,spec.presets[0].value[i]);}
            return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}; ScreenToClient(hwnd,&pt);
            int i=yota::hit(pt.x/factor,pt.y/factor,page);
            if(yota::knobParam(i) && drag<0) {
                clicks.tick(yota::Style(YOTA_INDEX),false);
                const float amount=(i==yota::Output?.5f:(yota::high(i)-yota::low(i))*.01f)*((wp&MK_SHIFT)?.1f:1.f);
                single(i,values[i]+amount*GET_WHEEL_DELTA_WPARAM(wp)/WHEEL_DELTA);
                return 0;
            }
            break;
        }
        case WM_MOUSELEAVE: tracking=false; hover=-1; redraw(); return 0;
        case WM_MOUSEMOVE: {
            if(!tracking) {
                TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,hwnd,0};
                tracking=TrackMouseEvent(&ev)!=FALSE;
            }
            const int i=target(lp);
            if(i!=hover) {hover=i; redraw();}
            if(drag>=0) {
                const int y=GET_Y_LPARAM(lp);
                const float dy=float(lastY-y)/factor; lastY=y;
                if(dy!=0) clicks.tick(yota::Style(YOTA_INDEX),false);
                if(dy!=0) change(drag,values[drag]+dy*(yota::high(drag)-yota::low(drag))/((wp&MK_SHIFT)?1800:180));
            }
            SetCursor(LoadCursor(nullptr,(drag>=0 || yota::knobParam(i))?IDC_SIZENS:i>=0?IDC_HAND:IDC_ARROW));
            return 0;
        }
        }
        return DefSubclassProc(hwnd,msg,wp,lp);
    }
public:
    Editor() : UI() {
        factor=1.2f*float(std::clamp(getScaleFactor(),1.,2.0));
        const int w=int(yota::width*factor+.5f), h=int(yota::height*factor+.5f);
        if(factor!=1) setSize(w,h);
        HWND parent=reinterpret_cast<HWND>(getWindow().getNativeWindowHandle());
        if(!parent) return;
        child=CreateWindowExW(0,L"STATIC",L"Yota FX",WS_CHILD|WS_VISIBLE|SS_NOTIFY,
                              0,0,w,h,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
        if(child) {
            SetWindowSubclass(child,dispatch,1,reinterpret_cast<DWORD_PTR>(this));
            redraw();
        }
    }
    ~Editor() override {
        if(child) {
            finish(); RemoveWindowSubclass(child,dispatch,1); DestroyWindow(child);
        }
    }
    void uiIdle() override {
        if(clicks.enabled()!=clicksLit) { clicksLit=clicks.enabled(); redraw(); }
    }
    void parameterChanged(uint32_t i,float value) override {
        if(i>=values.size()) return;
        const float next=yota::limit(i,value);
        if(values[i]==next) return;
        values[i]=next;
        for(int p=0;p<yota::presetCount;++p) {
            bool equal=true;
            for(int j=0;j<yota::params;++j) if(j!=yota::Bypass)
                if(std::abs(values[j]-spec.presets[p].value[j])>.01f) equal=false;
            if(equal) preset=p;
        }
        redraw();
    }
    void onResize(const ResizeEvent& ev) override {
        UI::onResize(ev);
        if(child) {
            factor=std::max(.1f,float(ev.size.getWidth())/yota::width);
            RECT client{};
            GetClientRect(child,&client);
            if(int(ev.size.getWidth())!=client.right || int(ev.size.getHeight())!=client.bottom)
                MoveWindow(child,0,0,ev.size.getWidth(),ev.size.getHeight(),TRUE);
        }
    }
};
UI* createUI() { return new Editor; }
END_NAMESPACE_DISTRHO
