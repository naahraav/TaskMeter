#pragma once
#include "model.h"

namespace tmeter {
struct Bar {
    HWND window=nullptr;
    RECT area{};
    std::vector<Space> used;
    UINT dpi=96;
    bool valid=false;
    bool side() const {return isSide(area);}
    int start() const {return side()?area.top:area.left;}
    int end() const {return side()?area.bottom:area.right;}
    int thickness() const {return side()?area.right-area.left:area.bottom-area.top;}
    void reserve(const RECT& r,int margin=3){
        RECT hit{};
        if(!IntersectRect(&hit,&area,&r))return;
        int begin=side()?hit.top:hit.left,finish=side()?hit.bottom:hit.right;
        used.emplace_back(std::max(start(),begin-margin),std::min(end(),finish+margin));
    }
};

// Explorer can publish an empty UI Automation tree while it rebuilds its buttons.
// Keep the last known gaps briefly, but never across a move or a change of display.
struct BarCache {
    Bar current;
    ULONGLONG lastGood=0;
    void update(Bar next,ULONGLONG now){
        if(next.valid) lastGood=now;
        else if(current.valid && now-lastGood<6000 && next.window==current.window &&
                next.dpi==current.dpi && EqualRect(&next.area,&current.area)) return;
        current=std::move(next);
    }
};

inline bool fillsMonitor(const RECT& window,const RECT& screen){
    return window.left<=screen.left && window.top<=screen.top &&
           window.right>=screen.right && window.bottom>=screen.bottom;
}
inline POINT barPoint(const RECT& bounds,int quarter){
    int x=isSide(bounds)?2:quarter,y=isSide(bounds)?quarter:2;
    return {bounds.left+(bounds.right-bounds.left)*x/4,bounds.top+(bounds.bottom-bounds.top)*y/4};
}

inline bool fullscreenOverBar(HWND task, const RECT& bounds){
    HWND fg=GetForegroundWindow();
    if(!fg || fg==task || fg==GetShellWindow()) return false;
    RECT r{};
    MONITORINFO m{sizeof(m)};
    if(!GetWindowRect(fg,&r) || !GetMonitorInfoW(MonitorFromWindow(task,MONITOR_DEFAULTTONULL),&m)
        || !fillsMonitor(r,m.rcMonitor)) return false;
    wchar_t cls[80]{};
    GetClassNameW(fg,cls,80);
    if(!wcscmp(cls,L"WorkerW") || !wcscmp(cls,L"Progman"))return false;

    // A maximized window or the shell may have a screen-sized rectangle even
    // though the taskbar remains interactive. Check the actual hit target.
    for(int i:{1,2,3}){
        POINT p=barPoint(bounds,i);
        if(GetAncestor(WindowFromPoint(p),GA_ROOT)!=fg)return false;
    }
    return true;
}

inline bool needsRaise(HWND widget, HWND task){
    // Keep tooltips and other topmost windows in front if Explorer is already below us.
    HWND top=GetTopWindow(nullptr);
    for(int i=0;top && i<128;++i,top=GetWindow(top,GW_HWNDNEXT)){
        if(top==widget)return false;
        if(top==task)return true;
    }
    return false;
}

inline void setLocked(HWND widget,bool locked){
    auto style=GetWindowLongPtrW(widget,GWL_EXSTYLE);
    if(bool(style&WS_EX_TRANSPARENT)!=locked)
        SetWindowLongPtrW(widget,GWL_EXSTYLE,locked?style|WS_EX_TRANSPARENT:style&~WS_EX_TRANSPARENT);
}
}
