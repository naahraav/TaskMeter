#pragma once
#include "model.h"

namespace tmeter {
struct Bar {
    HWND window=nullptr;
    RECT area{};
    std::vector<Space> used;
    UINT dpi=96;
    bool valid=false;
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
        POINT p{bounds.left+(bounds.right-bounds.left)*i/4,(bounds.top+bounds.bottom)/2};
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
