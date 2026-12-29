#pragma once
#include "quick_paint.h"
#include "menu.h"
#include <dwmapi.h>

namespace tmeter {
class QuickView {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    HWND win=nullptr,owner=nullptr;
    const Config& config;
    const Sample& sample;
    QuickHistory history;
    Ptr<ID2D1Factory> factory;
    Ptr<IDWriteFactory> write;
    Ptr<ID2D1HwndRenderTarget> target;
    int hover=-1,focused=-1,pressed=-1;
    bool bright=false,paused=false,glass=false;
    POINT anchor{};

    void theme(){
        bright=light(config,true);
        BOOL dark=!bright;
        DwmSetWindowAttribute(win,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
        DWM_WINDOW_CORNER_PREFERENCE round=DWMWCP_ROUND;
        DwmSetWindowAttribute(win,DWMWA_WINDOW_CORNER_PREFERENCE,&round,sizeof(round));
        DWM_SYSTEMBACKDROP_TYPE kind=DWMSBT_TRANSIENTWINDOW;
        MARGINS margins{-1};
        glass=SUCCEEDED(DwmSetWindowAttribute(win,DWMWA_SYSTEMBACKDROP_TYPE,&kind,sizeof(kind)))&&
              SUCCEEDED(DwmExtendFrameIntoClientArea(win,&margins));
    }
    void place(){
        HWND bar=taskbarFor(0);
        RECT task{},icon{};
        NOTIFYICONIDENTIFIER id{sizeof(id)};id.hWnd=owner;id.uID=1;
        POINT point=anchor;
        if(SUCCEEDED(Shell_NotifyIconGetRect(&id,&icon))&&!IsRectEmpty(&icon)){
            point={(icon.left+icon.right)/2,(icon.top+icon.bottom)/2};
        }
        MONITORINFO m{sizeof(m)};
        auto monitor=MonitorFromPoint(point,MONITOR_DEFAULTTONEAREST);
        if(!GetMonitorInfoW(monitor,&m))return;
        for(auto& candidate:taskbars())if(MonitorFromWindow(candidate.window,MONITOR_DEFAULTTONULL)==monitor){
            bar=candidate.window;break;
        }
        Edge edge=GetWindowRect(bar,&task)?taskbarEdge(task,m.rcMonitor):Edge::Bottom;
        UINT dpi=GetDpiForWindow(bar);
        auto r=quickBounds(m.rcWork,point,edge,dpi?dpi:96);
        RECT current{};
        if(GetWindowRect(win,&current)&&EqualRect(&current,&r))return;
        SetWindowPos(win,HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE);
    }
    void paint(HDC dc,bool printing){
        RECT r{};GetClientRect(win,&r);
        if(!r.right||!r.bottom)return;
        float sx=r.right/float(quickWidth),sy=r.bottom/float(quickHeight);
        auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        if(!printing&&!target){
            auto desc=D2D1::HwndRenderTargetProperties(win,D2D1::SizeU(r.right,r.bottom));
            factory->CreateHwndRenderTarget(props,desc,&target);
        }
        Ptr<ID2D1DCRenderTarget> fallback;
        ID2D1RenderTarget* surface=target.Get();
        if(printing||!surface){
            if(FAILED(factory->CreateDCRenderTarget(&props,&fallback))||FAILED(fallback->BindDC(dc,&r)))return;
            surface=fallback.Get();
        }
        surface->BeginDraw();
        surface->SetTransform(D2D1::Matrix3x2F::Scale(sx,sy));
        QuickPaint(factory.Get(),write.Get(),surface,config,sample,history,bright)
            .draw(paused,hover,focused,glass&&!fallback);
        if(FAILED(surface->EndDraw()))target.Reset();
    }
    int hit(LPARAM l){
        RECT r{};GetClientRect(win,&r);
        if(!r.right||!r.bottom)return -1;
        float x=GET_X_LPARAM(l)*float(quickWidth)/r.right,y=GET_Y_LPARAM(l)*float(quickHeight)/r.bottom;
        for(int i=0;i<QuickPaint::buttonCount;++i){
            auto b=QuickPaint::buttons[i];
            if(x>=b.left&&x<b.right&&y>=b.top&&y<b.bottom)return i;
        }
        return -1;
    }
    void choose(int i){
        dismiss();
        constexpr int actions[]={Open,0,Dashboard,TaskManagerAction};
        static_assert(std::size(actions)==QuickPaint::buttonCount);
        if(i>=0&&i<QuickPaint::buttonCount&&actions[i])PostMessageW(owner,WM_COMMAND,actions[i],0);
    }
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<QuickView*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(!self)return DefWindowProcW(h,msg,w,l);
        switch(msg){
            case WM_PAINT:{
                PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);
                self->paint(dc,false);EndPaint(h,&ps);return 0;
            }
            case WM_PRINTCLIENT:self->paint(reinterpret_cast<HDC>(w),true);return 0;
            case WM_ERASEBKGND:return 1;
            case WM_SIZE:self->target.Reset();InvalidateRect(h,nullptr,FALSE);return 0;
            case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)self->dismiss();return 0;
            case WM_CLOSE:self->dismiss();return 0;
            case WM_MOUSEMOVE:{
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,h,0};TrackMouseEvent(&track);
                int i=self->hit(l);
                if(i>=0)SetCursor(LoadCursorW(nullptr,IDC_HAND));
                if(i!=self->hover){self->hover=i;InvalidateRect(h,nullptr,FALSE);}
                return 0;
            }
            case WM_MOUSELEAVE:self->hover=-1;InvalidateRect(h,nullptr,FALSE);return 0;
            case WM_LBUTTONDOWN:self->pressed=self->hit(l);SetCapture(h);return 0;
            case WM_CAPTURECHANGED:self->pressed=-1;return 0;
            case WM_LBUTTONUP:{
                int i=self->pressed;ReleaseCapture();
                if(i>=0&&i==self->hit(l))self->choose(i);
                return 0;
            }
            case WM_KEYDOWN:
                if(w==VK_ESCAPE)self->dismiss();
                if(w==VK_TAB){
                    bool back=GetKeyState(VK_SHIFT)<0;
                    int& i=self->focused;
                    constexpr int count=QuickPaint::buttonCount;
                    i=i<0?(back?count-1:0):(i+(back?count-1:1))%count;
                    InvalidateRect(h,nullptr,FALSE);
                }
                if(w==VK_RETURN||w==VK_SPACE)self->choose(self->focused<0?2:self->focused);
                return 0;
        }
        return DefWindowProcW(h,msg,w,l);
    }
public:
    QuickView(const Config& c,const Sample& s):config(c),sample(s){}
    ~QuickView(){if(win)DestroyWindow(win);}
    void dismiss(){
        if(!win)return;
        if(GetCapture()==win)ReleaseCapture();
        if(IsWindowVisible(win))ShowWindow(win,SW_HIDE);
        target.Reset();
        focused=hover=pressed=-1;
    }
    void update(bool pause){
        paused=pause;
        history.add(sample,rates[config.rate]);
        if(!win||!IsWindowVisible(win))return;
        if(bright!=light(config,true))theme();
        place();InvalidateRect(win,nullptr,FALSE);
    }
    bool show(HWND host,bool pause){
        owner=host;paused=pause;
        if(!factory&&FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf())))return false;
        if(!write&&FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(write.GetAddressOf()))))return false;
        if(!win){
            WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.lpszClassName=L"TaskMeter.QuickView";
            cls.hInstance=GetModuleHandleW(nullptr);cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
            if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
            win=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,cls.lpszClassName,L"TaskMeter Quick View",
                WS_POPUP,0,0,quickWidth,quickHeight,nullptr,nullptr,cls.hInstance,nullptr);
            if(!win)return false;
            SetWindowLongPtrW(win,GWLP_USERDATA,(LONG_PTR)this);
        }
        GetCursorPos(&anchor);
        theme();place();
        ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(win);
        InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);
        return true;
    }
};
}
