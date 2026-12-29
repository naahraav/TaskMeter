#include "hardware.h"
#include "overlay.h"
#include "quick_view.h"
#include <thread>
#include <mutex>
#include <fstream>
using namespace tmeter;
constexpr UINT Tray=WM_APP+1, Ready=WM_APP+2;
constexpr UINT_PTR VisibilityTimer=1;
const UINT taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
struct Monitor {
    HWND host=nullptr,widget=nullptr,widgetBar=nullptr;
    NOTIFYICONDATAW icon{sizeof(icon)};
    Config config=Config::read();
    Overlay overlay;
    TrayMenu menu;
    Channel channel;
    ThermalLink sensors;
    Sample sample;
    QuickView quick{config,sample};
    Bar bar;
    bool paused=false,askAfterFirstSample=false;
    std::array<ULONGLONG,5> warned{};
    std::mutex mutex;
    Config requested=config;
    bool stop=false,hold=false;
    HANDLE wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    std::thread worker;
    Sample last;
    Bar latest;
    void poll(){
        CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        {
            Hardware hardware;Placement placement;
            ULONGLONG nextBar=0,nextRead=0;
            Sample value;BarCache area;
            bool reset=true;
            for(;;){
                Config c;bool pause=false;
                {std::lock_guard guard(mutex);if(stop)break;c=requested;pause=hold;}
                auto now=GetTickCount64();
                // Detect a position change even if Explorer sends no settings
                // notification. Only rescan UI Automation on a change or timeout.
                RECT live{};
                HWND task=area.current.window;
                bool moved=task&&(!GetWindowRect(task,&live)||!EqualRect(&live,&area.current.area)
                                ||GetDpiForWindow(task)!=area.current.dpi);
                bool freshBar=reset||moved||now>=nextBar;
                bool freshData=reset||now>=nextRead;
                if(freshBar){
                    auto next=placement.scan(c.display);
                    nextBar=now+(moved?300:next.valid?3000:800);
                    area.update(std::move(next),now);
                }
                if(freshData){
                    if(!pause) value=hardware.read(c,&sensors);
                    if(!c.cpuSensor){
                        value.thermal={};value.cpuTemp=-1;value.cpuSource[0]=0;
                    }
                    value.paused=pause;nextRead=now+rates[c.rate];
                }
                if(freshBar||freshData){
                    {std::lock_guard guard(mutex);last=value;latest=area.current;}
                    PostMessageW(host,Ready,0,0);
                }
                auto due=std::min(nextRead,nextBar);
                now=GetTickCount64();
                DWORD wait=due>now?DWORD(std::min<ULONGLONG>(due-now,250)):20;
                reset=WaitForSingleObject(wake,wait)==WAIT_OBJECT_0;
            }
        }
        CoUninitialize();
    }
    void refresh(){
        sensors.setMode(!config.cpuSensor?SensorMode::Stop:paused?SensorMode::Pause:SensorMode::Run);
        if(widget)setLocked(widget,config.locked);
        overlay.sync(widget,config,bar);
        {std::lock_guard guard(mutex);requested=config;hold=paused;}
        SetEvent(wake);
    }
    void dropWidget(){
        KillTimer(host,VisibilityTimer);
        if(widget)DestroyWindow(widget);
        widget=nullptr;widgetBar=nullptr;
        overlay.reset(false);
    }
    void render(){
        if(widgetBar!=bar.window||!IsWindow(bar.window))dropWidget();
        if(!bar.valid||!config.shown){
            if(widget)ShowWindow(widget,SW_HIDE);
            return;
        }
        if(!widget){
            // Start and Search can promote the taskbar above all desktop topmost
            // windows. Hosting our layered window as a child follows that switch
            // and also follows auto-hide without changing Explorer's own styles.
            auto instance=GetModuleHandleW(nullptr);
            DWORD ex=WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_NOPARENTNOTIFY;
            if(config.locked)ex|=WS_EX_TRANSPARENT;
            widget=CreateWindowExW(ex,L"TaskMeter.Widget",L"TaskMeter readings",WS_CHILD,
                                  0,0,0,0,bar.window,nullptr,instance,nullptr);
            overlay.reset(widget!=nullptr);
            if(!widget){
                // Some alternate taskbars do not accept child windows.
                widget=CreateWindowExW(ex|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,L"TaskMeter.Widget",
                                      L"TaskMeter readings",WS_POPUP,0,0,0,0,nullptr,nullptr,instance,nullptr);
                if(!widget)return;
                SetTimer(host,VisibilityTimer,200,nullptr);
            }
            widgetBar=bar.window;
            SetWindowLongPtrW(widget,GWLP_USERDATA,(LONG_PTR)this);
        }
        overlay.paint(widget,config,sample,bar);
    }
    void tray(){
        icon.hWnd=host;icon.uID=1;
        icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;icon.uCallbackMessage=Tray;
        icon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCE(1));
        wcscpy_s(icon.szTip,L"TaskMeter • Right-click for options");
        Shell_NotifyIconW(NIM_ADD,&icon);
    }
    void alert(int id,bool trigger,const wstring& message){
        auto now=GetTickCount64();
        if(!trigger || (warned[id]&&now-warned[id]<300000))return;
        warned[id]=now;
        auto n=icon;n.uFlags=NIF_INFO;n.dwInfoFlags=NIIF_WARNING|NIIF_RESPECT_QUIET_TIME;
        wcscpy_s(n.szInfoTitle,L"TaskMeter");wcscpy_s(n.szInfo,message.c_str());
        Shell_NotifyIconW(NIM_MODIFY,&n);
    }
    void ready(){
        {std::lock_guard guard(mutex);sample=last;bar=latest;}
        channel.transfer(sample,true);
        if(auto ui=FindWindowW(SettingsClass,nullptr))PostMessageW(ui,SampleReady,0,0);
        render();
        quick.update(paused);
        const auto& s=sample;
        auto tip=wstring(paused?L"TaskMeter • Paused":L"TaskMeter")+L"\nCPU "+number(s.cpu,L"%")+L"   RAM "+number(s.memory,L"%")+
            L"\nGPU "+number(s.gpu,L"%")+L"   "+number(s.gpuTemp,L"°C")+L"\n↑ "+speed(s.up,config.bytes)+L"   ↓ "+speed(s.down,config.bytes);
        if(overlay.hidden)tip+=L"\nSome metrics do not fit";
        icon.uFlags=NIF_TIP;wcsncpy_s(icon.szTip,tip.c_str(),_TRUNCATE);Shell_NotifyIconW(NIM_MODIFY,&icon);
        if(paused)return;
        alert(0,config.warnCpu&&s.cpuTemp>=config.maxCpu,L"High CPU temperature  "+number(s.cpuTemp,L"°C"));
        alert(1,config.warnGpu&&s.gpuTemp>=config.maxGpu,L"High GPU temperature  "+number(s.gpuTemp,L"°C"));
        alert(2,config.warnRam&&s.memory>=config.maxRam,L"High memory usage  "+number(s.memory,L"%"));
        if(config.warnDisk&&s.drive==config.drive&&s.capacityBytes&&s.freeBytes<=config.minDisk*GB)
            alert(3,true,L"Free disk space  "+diskSize(s.freeBytes));
        alert(4,config.warnBattery&&s.power==BatteryState::OnBattery&&s.battery>=0&&s.battery<=config.minBattery,L"Low battery  "+number(s.battery,L"%"));
    }
    void open(int page){
        if(auto old=FindWindowW(SettingsClass,nullptr)){
            DWORD pid=0;GetWindowThreadProcessId(old,&pid);AllowSetForegroundWindow(pid);
            PostMessageW(old,Navigate,page,0);
        }else if(!launch(L"TaskMeter.Settings.exe",to_wstring(page)))MessageBoxW(host,L"Cannot start TaskMeter.Settings.exe",L"TaskMeter",MB_ICONERROR);
    }
    void command(int id){
        switch(id){
            case Quick:if(!quick.show(host,paused))open(Home);break;
            case Dashboard:open(Home);break;
            case Open:open(Metrics);break;
            case EditLayout:open(Layout);break;
            case EditTheme:open(Appearance);break;
            case TaskManagerAction:{
                wchar_t system[MAX_PATH]{};
                auto n=GetSystemDirectoryW(system,MAX_PATH);
                if(!n||n>=MAX_PATH||(INT_PTR)ShellExecuteW(host,L"open",(fs::path(system)/L"Taskmgr.exe").c_str(),
                                                          nullptr,system,SW_SHOWNORMAL)<=32)
                    MessageBoxW(host,L"Windows could not open Task Manager.",L"TaskMeter",MB_ICONWARNING);
                break;
            }
            case Toggle:case ToggleLock:{
                auto next=Config::read();
                if(id==Toggle)next.shown=!next.shown;
                else next.locked=!next.locked;
                if(next.save()){
                    config=next;
                    if(auto s=FindWindowW(SettingsClass,nullptr))PostMessageW(s,Reload,0,0);
                    refresh();
                }else MessageBoxW(host,L"Could not save settings.",L"TaskMeter",MB_ICONERROR);
                break;
            }
            case Pause:paused=!paused;refresh();break;
            case Quit:PostMessageW(host,WM_CLOSE,0,0);break;
        }
    }
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=(Monitor*)GetWindowLongPtrW(h,GWLP_USERDATA);
        if(!self)return DefWindowProcW(h,m,w,l);
        if(m==taskbarCreated&&h==self->host){self->tray();self->refresh();return 0;}
        switch(m){
            case WM_NCDESTROY:
                if(h==self->widget)self->widget=nullptr;
                SetWindowLongPtrW(h,GWLP_USERDATA,0);
                break;
            case Tray:
                if(l==WM_RBUTTONUP) self->menu.show(h,self->config,self->paused);
                if(l==WM_LBUTTONUP) self->command(trayCommand(self->config.trayAction));
                return 0;
            case WM_NCHITTEST:
                if(h==self->widget&&self->config.locked)return HTTRANSPARENT;
                break;
            case WM_LBUTTONUP:case WM_RBUTTONUP:
                if(h!=self->widget||self->config.locked)return 0;
                if(m==WM_LBUTTONUP)self->open(Home);
                else self->menu.show(self->host,self->config,self->paused);
                return 0;
            case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
            case WM_TIMER:
                if(w==VisibilityTimer)self->overlay.sync(self->widget,self->config,self->bar);
                return 0;
            case Ready:
                self->ready();
                // Publish the taskbar and Quick View before Windows asks for
                // optional sensor access. ShellExecute may pump more messages.
                if(self->askAfterFirstSample){
                    self->askAfterFirstSample=false;
                    if(self->config.cpuSensor&&self->config.askSensors)requestSensors(h);
                }
                return 0;
            case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:case WM_DPICHANGED:self->refresh();return 0;
            case Reload:self->config=Config::read();self->refresh();return 0;
            case Navigate:self->open(Metrics);return 0;
            case WM_COMMAND:self->command(LOWORD(w));return 0;
            case WM_CLOSE:
                if(h!=self->host)break;
                if(auto s=FindWindowW(SettingsClass,nullptr))PostMessageW(s,WM_CLOSE,0,0);
                PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    int run(bool background){
        WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=HostClass;
        cls.lpfnWndProc=proc;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        RegisterClassW(&cls);
        host=CreateWindowExW(WS_EX_TOOLWINDOW,HostClass,L"TaskMeter",WS_POPUP,0,0,0,0,nullptr,nullptr,cls.hInstance,nullptr);
        cls.lpszClassName=L"TaskMeter.Widget";RegisterClassW(&cls);
        if(!host)return 1;
        SetWindowLongPtrW(host,GWLP_USERDATA,(LONG_PTR)this);
        sensors.connect(GetCurrentProcessId(),true);
        sensors.setMode(config.cpuSensor?SensorMode::Run:SensorMode::Stop);
        tray();
        askAfterFirstSample=config.cpuSensor&&config.askSensors;
        worker=std::thread([this]{poll();});
        if(!background)open(Metrics);
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        sensors.setMode(SensorMode::Stop);
        quick.dismiss();
        dropWidget();
        Shell_NotifyIconW(NIM_DELETE,&icon);
        {std::lock_guard guard(mutex);stop=true;}
        SetEvent(wake);worker.join();CloseHandle(wake);
        DestroyWindow(host);
        return 0;
    }
};
int probe(){
    Hardware h;Placement p;
    auto b=p.scan();h.read({});Sleep(1100);auto s=h.read({});
    std::wofstream f(folder()/L"probe.txt");
    f<<L"CPU "<<s.cpu<<L" RAM "<<s.memory<<L" GPU "<<s.gpuName<<L" "<<s.gpu<<L" Temp "<<s.gpuTemp<<L" CPU Temp "<<s.cpuTemp
     <<L" Disk "<<s.disk<<L" Free "<<s.freeBytes/GB<<L" Network "<<s.up<<L"/"<<s.down<<L" Battery "<<s.battery<<L"\n";
    for(auto& display:taskbars()){
        auto current=p.scan(display.id);
        auto r=current.area;
        Overlay view;
        auto frame=view.measure(Config::read(),s,current);
        auto dest=frame.bounds;
        f<<L"Taskbar "<<display.id<<L" at "<<r.left<<L","<<r.top<<L" "<<r.right<<L","<<r.bottom
         <<L" buttons "<<current.used.size()<<(current.side()?L" vertical":L" horizontal")
         <<L" groups "<<frame.track.count<<L"/"<<frame.items.size()
         <<L" widget "<<dest.left<<L","<<dest.top<<L" "<<dest.right<<L","<<dest.bottom<<L"\n";
    }
    return s.cpu>=0&&s.memory>0&&s.capacityBytes>0&&b.valid?0:1;
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int code=0;
    if(wcsstr(args,L"--probe")) code=probe();
    else{
        bool bg=wcsstr(args,L"--background")!=nullptr;
        auto lock=CreateMutexW(nullptr,FALSE,L"Local\\TaskMeter.Instance.1");
        if(GetLastError()==ERROR_ALREADY_EXISTS){
            if(!bg) if(auto old=FindWindowW(HostClass,nullptr)) PostMessageW(old,Navigate,0,0);
        }else code=Monitor{}.run(bg);
        if(lock)CloseHandle(lock);
    }
    CoUninitialize();return code;
}
