#pragma once
#include "model.h"
#include <dwmapi.h>
#include <windowsx.h>
namespace tmeter {
enum Action { Quick=99,Dashboard,Open,Toggle,ToggleLock,Pause,EditLayout,EditTheme,TaskManagerAction,Quit };
inline Action trayCommand(int choice){
    return choice==ShowDashboard?Dashboard:choice==ShowSettings?Open:Quick;
}
class TrayMenu {
    static constexpr int count=Quit-Quick+1;
    HWND win=nullptr,owner=nullptr;
    int selected=-1;
    bool white=false,shown=true,locked=true,paused=false;
    float dpi=1;
    int px(int n)const{return int(n*dpi+.5f);}
    int y(int i)const{return px(70+36*i+(i>=3?10:0)+(i==count-1?10:0));}
    int hit(int my)const{
        for(int i=0;i<count;++i) if(my>=y(i)&&my<y(i)+px(36))return i;
        return -1;
    }
    void paint(){
        PAINTSTRUCT ps{};auto out=BeginPaint(win,&ps);
        RECT r{}; GetClientRect(win,&r);
        auto dc=CreateCompatibleDC(out);auto bmp=CreateCompatibleBitmap(out,r.right,r.bottom);
        auto prev=SelectObject(dc,bmp);
        auto bg=white?RGB(247,248,251):RGB(32,36,44);
        auto fg=white?RGB(24,26,32):RGB(250,250,250);
        auto secondary=white?RGB(84,87,91):RGB(199,205,215);
        auto color=white?RGB(225,230,239):RGB(60,66,76);
        auto brush=CreateSolidBrush(bg);FillRect(dc,&r,brush);DeleteObject(brush);
        SetBkMode(dc,TRANSPARENT);
        auto label=[&](int x,int y,int sz,COLORREF c,const wchar_t* t,int weight=400,bool icon=false){
            HFONT f=CreateFontW(-px(sz),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,icon?L"Segoe Fluent Icons":L"Segoe UI");
            auto old=SelectObject(dc,f);
            SetTextColor(dc,c);TextOutW(dc,px(x),y,t,(int)wcslen(t));
            SelectObject(dc,old);DeleteObject(f);
        };
        DrawIconEx(dc,px(17),px(17),LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCE(1)),px(28),px(28),0,nullptr,DI_NORMAL);
        label(57,px(10),16,fg,L"TaskMeter",600);
        label(57,px(34),10,paused?RGB(241,167,53):RGB(31,201,132),L"●");
        label(71,px(31),13,secondary,paused?L"Monitoring paused":L"Monitoring active");
        auto hl=CreateSolidBrush(color);
        for(int top:{y(0),y(3),y(count-1)}){
            int h=top-px(5);
            RECT line{px(10),h,r.right-px(10),h+1};FillRect(dc,&line,hl);
        }
        const wchar_t* labels[]={L"Quick View",L"Open dashboard",L"Settings",L"Show taskbar monitor",L"Lock taskbar monitor",paused?L"Resume monitoring":L"Pause monitoring",L"Layout",L"Appearance",L"Task Manager",L"Exit TaskMeter"};
        const wchar_t* icons[]={L"\uE9D9",L"\uE80F",L"\uE713",shown?L"\uE73E":L"",locked?L"\uE73E":L"",paused?L"\uE768":L"\uE769",L"\uE8A1",L"\uE790",L"\uE9D2",L"\uE7E8"};
        static_assert(std::size(labels)==count && std::size(icons)==count);
        for(int i=0;i<count;++i){
            int top=y(i);
            if(i==selected){
                auto b=SelectObject(dc,hl),p=SelectObject(dc,GetStockObject(NULL_PEN));
                RoundRect(dc,px(5),top,r.right-px(5),top+px(36),px(9),px(9));
                SelectObject(dc,p);SelectObject(dc,b);
            }
            label(18,top+px(10),16,fg,icons[i],400,true);
            label(50,top+px(8),14,fg,labels[i]);
        }
        DeleteObject(hl);
        BitBlt(out,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
        SelectObject(dc,prev);DeleteObject(bmp);DeleteDC(dc);EndPaint(win,&ps);
    }
    void choose(int i){
        ShowWindow(win,SW_HIDE);
        if(i>=0)PostMessageW(owner,WM_COMMAND,Quick+i,0);
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto a=(TrayMenu*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!a)return DefWindowProcW(h,m,w,l);
        switch(m){
            case WM_PAINT:a->paint();return 0;
            case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE)ShowWindow(h,SW_HIDE);return 0;
            case WM_MOUSEMOVE:{
                int i=a->hit(GET_Y_LPARAM(l));
                if(a->selected!=i){a->selected=i;InvalidateRect(h,nullptr,FALSE);}return 0;
            }
            case WM_LBUTTONUP:a->choose(a->hit(GET_Y_LPARAM(l)));return 0;
            case WM_KEYDOWN:
                if(w==VK_ESCAPE)a->choose(-1);
                if(w==VK_RETURN)a->choose(a->selected);
                if(w==VK_UP||w==VK_DOWN){
                    int current=a->selected<0&&w==VK_UP?0:a->selected;
                    a->selected=(current+(w==VK_UP?count-1:1))%count;InvalidateRect(h,nullptr,FALSE);
                }
                return 0;
            case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
public:
    void show(HWND h,const Config& c,bool pause){
        owner=h;white=light(c);shown=c.shown;locked=c.locked;paused=pause;selected=-1;
        if(!win){
            WNDCLASSW cls{};cls.lpfnWndProc=proc;cls.lpszClassName=L"TaskMeter.Flyout";cls.hInstance=GetModuleHandleW(nullptr);
            cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&cls);
            win=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,cls.lpszClassName,L"TaskMeter menu",WS_POPUP|WS_BORDER,0,0,1,1,nullptr,nullptr,cls.hInstance,nullptr);
            SetWindowLongPtrW(win,GWLP_USERDATA,(LONG_PTR)this);
        }
        BOOL dark=!white;DwmSetWindowAttribute(win,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
        DWM_WINDOW_CORNER_PREFERENCE round=DWMWCP_ROUND;DwmSetWindowAttribute(win,DWMWA_WINDOW_CORNER_PREFERENCE,&round,sizeof(round));
        POINT p;GetCursorPos(&p);
        auto display=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};if(!GetMonitorInfoW(display,&mi))return;
        dpi=GetDpiForWindow(h)/96.f;
        for(auto& item:taskbars())if(MonitorFromWindow(item.window,MONITOR_DEFAULTTONULL)==display){
            dpi=GetDpiForWindow(item.window)/96.f;break;
        }
        // Keep every action reachable on small, scaled displays.
        float fitX=(mi.rcWork.right-mi.rcWork.left-14)/260.f;
        float fitY=(mi.rcWork.bottom-mi.rcWork.top-14)/(70+36*(count-1)+20+45.f);
        dpi=std::min({dpi,fitX,fitY});
        if(dpi<=0)return;
        int width=px(260),height=y(count-1)+px(45);
        int x=std::clamp(int(p.x-width/2),int(mi.rcWork.left+6),int(mi.rcWork.right-width-6));
        int y=std::clamp(int(p.y-height-6),int(mi.rcWork.top+6),int(mi.rcWork.bottom-height-6));
        SetWindowPos(win,HWND_TOPMOST,x,y,width,height,SWP_SHOWWINDOW);
        SetForegroundWindow(win);SetFocus(win);InvalidateRect(win,nullptr,FALSE);
    }
};
}
