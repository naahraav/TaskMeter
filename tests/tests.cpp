#include "../src/overlay.h"
#include "../src/reorder.h"
#include "../src/quick_view.h"
#include <cassert>
#include <iostream>
using namespace tmeter;
void quickAndColors(){
    Config c;Sample s;
    assert(trayCommand(c.trayAction)==Quick);
    assert(trayCommand(ShowDashboard)==Dashboard&&trayCommand(ShowSettings)==Open);
    assert(trayCommand(99)==Quick);
    c.trayAction=-30;c.colorLimits[0]={90,80,30};c.colorLimits[7]={1,2,3};c.validate();
    assert(c.trayAction==ShowQuick&&c.colorLimits==defaultLimits());
    for(auto& rule:rules)assert(!smartLevel(c,rule.metric,s));
    s.cpuTemp=69;assert(reading(CpuTemp,c,s).a.level==0);
    s.cpuTemp=70;assert(reading(CpuTemp,c,s).a.level==1);
    s.cpuTemp=80;assert(reading(CpuTemp,c,s).a.level==2);
    s.cpuTemp=90;assert(reading(CpuTemp,c,s).a.level==3);
    c.colorLimits[0]={88,95,100};
    s.gpuTemp=90;
    assert(smartLevel(c,CpuTemp,s)==1&&smartLevel(c,GpuTemp,s)==3);
    s.cpu=95;s.gpu=80;s.vram=90;s.memory=85;
    auto ram=reading(Ram,c,s);
    assert(ram.a.level==2&&ram.b.level==2);
    s.memory=84.6;
    assert(reading(Ram,c,s).a.value==L"85%"&&reading(Ram,c,s).a.level==2);
    s.memory=84.4;
    assert(reading(Ram,c,s).a.value==L"84%"&&reading(Ram,c,s).a.level==1);
    assert(smartLevel(c,Cpu,s)==3&&smartLevel(c,Gpu,s)==1&&smartLevel(c,Vram,s)==2);
    assert(ram.a.color(c,false,0)==levelColor(2,false)&&ram.a.color(c,true,0)==levelColor(2,true));
    s.drive=c.drive;s.capacityBytes=120ull<<30;s.freeBytes=5ull<<30;
    assert(!reading(Disk,c,s).a.level&&reading(Disk,c,s).b.level==3);
    s.freeBytes++;assert(reading(Disk,c,s).b.level==2);
    s.drive++;assert(!reading(Disk,c,s).b.level);
    s.battery=10;s.power=BatteryState::OnBattery;
    assert(smartLevel(c,Battery,s)==3);
    s.power=BatteryState::Charging;
    assert(!smartLevel(c,Battery,s)&&reading(Battery,c,s).a.color(c,false,0)==0x4ade80);
    s.power=BatteryState::PluggedIn;
    assert(!smartLevel(c,Battery,s)&&reading(Battery,c,s).a.color(c,false,0)==0xffffff);
    c.enabled.fill(false);c.enabled[CpuTemp]=true;
    assert(groups(c,s).front().a.level==1&&sideGroups(c,s,false).front().a.level==1);
    c.smartColors=false;
    assert(!groups(c,s).front().a.level&&!sideGroups(c,s,false).front().a.level);
    QuickHistory history;
    for(int i=1;i<=200;++i){s.stamp=i*500;history.add(s,500);}
    assert(history.points.size()==121&&history.points.front().stamp==40000);
    history.add(s,500);assert(history.points.size()==121);
    s.paused=true;s.stamp+=500;history.add(s,500);assert(history.points.back().stamp==100000);
    s.paused=false;history.add(s,500);assert(history.points.back().gap);
    s.stamp+=70000;history.add(s,1000);assert(history.points.size()==1);
    for(auto work:{RECT{0,0,1920,1032},RECT{-1366,122,-48,890},RECT{50,-800,350,-465}}){
        for(auto edge:{Edge::Top,Edge::Right,Edge::Left,Edge::Bottom}){
            auto b=quickBounds(work,{work.right+30,work.bottom+30},edge,144);
            assert(b.left>work.left&&b.top>work.top&&b.bottom<work.bottom&&b.right<work.right);
            assert(!IsRectEmpty(&b));
            if(edge==Edge::Left)assert(b.left==work.left+15);
            if(edge==Edge::Top)assert(b.top==work.top+15);
            if(edge==Edge::Right)assert(b.right==work.right-15);
            if(edge==Edge::Bottom)assert(b.bottom==work.bottom-15);
        }
    }
}
void quickWindow(){
    Config c;Sample sample;
    c.theme=1;
    QuickView flyout(c,sample);
    auto host=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"Test host",WS_POPUP,0,0,0,0,
        nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(host);
    for(int i=1;i<=61;++i){
        sample.stamp=i*1000;sample.cpu=20+10*std::sin(i*.7);sample.gpu=25+10*std::cos(i*.4);
        flyout.update(false);
    }
    auto find=[]{
        HWND h=nullptr;
        while((h=FindWindowExW(nullptr,h,L"TaskMeter.QuickView",nullptr))){
            DWORD pid{};GetWindowThreadProcessId(h,&pid);
            if(pid==GetCurrentProcessId())break;
        }
        return h;
    };
    assert(!find());
    assert(flyout.show(host,false));
    auto h=find();assert(h&&IsWindowVisible(h));
    for(int i=0;i<6;++i)assert(flyout.show(host,false)&&find()==h);
    SendMessageW(h,WM_KEYDOWN,VK_ESCAPE,0);assert(!IsWindowVisible(h));
    c.theme=2;
    for(int action:{Open,Dashboard,TaskManagerAction}){
        assert(flyout.show(host,true)&&find()==h);
        if(action==Open)SendMessageW(h,WM_KEYDOWN,VK_TAB,0);
        if(action==TaskManagerAction)for(int i=0;i<4;++i)SendMessageW(h,WM_KEYDOWN,VK_TAB,0);
        SendMessageW(h,WM_KEYDOWN,VK_RETURN,0);
        MSG m{};assert(PeekMessageW(&m,host,WM_COMMAND,WM_COMMAND,PM_REMOVE)&&m.wParam==action);
        assert(!IsWindowVisible(h));
    }
    assert(flyout.show(host,false));
    SendMessageW(h,WM_ACTIVATE,WA_INACTIVE,0);assert(!IsWindowVisible(h));
    for(int action:{Dashboard,TaskManagerAction}){
        assert(flyout.show(host,false));
        RECT bounds{};GetClientRect(h,&bounds);
        auto pt=MAKELPARAM(bounds.right*(action==Dashboard?1:3)/4,bounds.bottom*94/100);
        SendMessageW(h,WM_LBUTTONDOWN,MK_LBUTTON,pt);
        SendMessageW(h,WM_LBUTTONUP,0,pt);
        MSG m{};assert(PeekMessageW(&m,host,WM_COMMAND,WM_COMMAND,PM_REMOVE)&&m.wParam==action);
        assert(!IsWindowVisible(h));
    }
    TrayMenu menu;menu.show(host,c,false);
    HWND popup=FindWindowW(L"TaskMeter.Flyout",nullptr);
    DWORD popupPid{};GetWindowThreadProcessId(popup,&popupPid);
    assert(popupPid==GetCurrentProcessId());
    SendMessageW(popup,WM_KEYDOWN,VK_UP,0);
    SendMessageW(popup,WM_KEYDOWN,VK_UP,0);
    SendMessageW(popup,WM_KEYDOWN,VK_RETURN,0);
    MSG m{};assert(PeekMessageW(&m,host,WM_COMMAND,WM_COMMAND,PM_REMOVE)&&m.wParam==TaskManagerAction);
    DestroyWindow(popup);
    DestroyWindow(host);
    std::cout<<"Quick View: single window, reopen, close and navigation passed.\n";
}
void adaptiveLayout(){
    Config c;Sample sample;
    c.enabled.fill(true);c.enabled[Vram]=c.enabled[Uptime]=false;
    c.order={Network,Ram,CpuTemp,GpuTemp,Cpu,Gpu,Battery,Disk,Vram,Uptime};
    sample.up=125000;sample.down=1500;
    sample.battery=60;sample.power=BatteryState::Charging;
    sample.drive=c.drive;sample.disk=5;
    auto simple=sideGroups(c,sample,false);
    assert(simple.size()==8&&sideLines(simple[0])==2&&simple[0].a.value==L"↑1.0Mb");
    assert(simple[0].b.value==L"↓12kb"&&simple[0].b.tone==LineTone::Download);
    assert(simple[1].a.label==L"RAM"&&simple[1].b.value.empty());
    assert(simple[6].a.tone==LineTone::Charging&&simple[6].b.value.empty());
    assert(sideRate(-1,true)==L"—"&&sideRate(125000,true)==L"125kB");
    auto detailed=sideGroups(c,sample,true);
    assert(sideLines(detailed[1])==3&&detailed[6].b.value==L"AC");
    assert(detailed.back().a.label==L"C:"&&detailed.back().a.value==L"5%");
    assert(sideLines(detailed.back())==3);

    RECT screen{-1920,-180,0,900};
    Bar top{nullptr,{-1920,-180,0,-132},{},96,true};
    Bar bottom{nullptr,{-1920,852,0,900},{},96,true};
    Bar left{nullptr,{-1920,-180,-1872,900},{},96,true};
    Bar right{nullptr,{-48,-180,0,900},{},96,true};
    assert(taskbarEdge(top.area,screen)==Edge::Top&&taskbarEdge(bottom.area,screen)==Edge::Bottom);
    assert(taskbarEdge(left.area,screen)==Edge::Left&&taskbarEdge(right.area,screen)==Edge::Right);
    assert(barPoint(left.area,1).y==90&&barPoint(left.area,3).x==-1896);
    assert(barPoint(top.area,3).x==-480&&barPoint(top.area,1).y==-156);
    left.reserve({-1910,120,-1880,605});left.reserve({-1918,680,-1874,920});
    left.reserve({-48,-180,0,900}); // different monitor
    assert(left.used.size()==2&&left.used[0]==Space(117,608)&&left.used[1]==Space(677,900));
    right.used=left.used;
    top.reserve({-1120,-180,-700,-132});top.reserve({-180,-180,0,-132});
    assert(top.used[0]==Space(-1123,-697)&&top.used[1]==Space(-183,0));
    bottom.used=top.used;
    Overlay view;
    for(const auto& bar:{bottom,left,top,right,bottom}){
        auto frame=view.measure(c,sample,bar);
        auto r=frame.bounds;
        assert(frame.track.count==frame.items.size()&&frame.track.count>0);
        if(bar.side()){
            assert(frame.track.count==8&&r.left==bar.area.left&&r.right==bar.area.right);
            assert(r.top>=-180&&r.bottom<=117&&frame.track.gap==4);
        }else{
            assert(r.top==bar.area.top&&r.bottom==bar.area.bottom);
            assert(r.left>=-1920&&r.right<=-1123);
        }
    }
    c.compact=true;c.position=1;c.sidePosition=1;c.sideOffset=9;c.sideDetails=true;
    right.used={{-180,100},{820,900}};
    auto frame=view.measure(c,sample,right);
    assert(frame.track.count==8&&frame.bounds.bottom==811&&sideLines(frame.items[1])==3);
    right.used={{-180,690},{820,900}};
    frame=view.measure(c,sample,right);
    assert(frame.track.count==4&&frame.bounds.top>=690&&frame.bounds.bottom<=820);
    assert(frame.items[0].a.value==simple[0].a.value&&frame.items[1].a.label==L"RAM");
    assert(sideLines(frame.items[1])==2);
    right.used={{-180,900}};
    assert(!view.measure(c,sample,right).track.count);
    right.used={{-180,795},{820,900}};
    assert(!view.measure(c,sample,right).track.count);
    Bar scaled{nullptr,{1920,0,1980,1200},{{296,1200}},120,true};
    frame=view.measure(c,sample,scaled);
    assert(frame.track.count==8&&frame.bounds.top>=0&&frame.bounds.bottom<=296);
    c.shown=false;assert(!view.measure(c,sample,scaled).track.count);
    c.shown=true;c.enabled.fill(false);
    assert(!view.measure(c,sample,left).track.count);
    c.sideSize=42;c.sideGap=-80;c.sideOffset=2000;c.sidePosition=-2;c.validate();
    assert(c.sideSize==18&&c.sideGap==4&&c.sideOffset==600&&c.sidePosition==0);
    assert(c.size==12&&c.offset==12&&c.position==1&&c.compact);
}
// Exercise the actual layered window while an off-screen parent changes
// orientation. Explorer and the user's taskbar settings are never modified.
void renderTransitions(){
    int x=GetSystemMetrics(SM_XVIRTUALSCREEN)-2400,y=-400;
    HWND parent=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"Test taskbar",
        WS_POPUP,x,y,1920,48,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(parent);
    ShowWindow(parent,SW_SHOWNOACTIVATE);
    HWND widget=CreateWindowExW(WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,L"STATIC",L"",
        WS_CHILD,0,0,0,0,parent,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(widget);
    Overlay overlay;overlay.reset(true);
    Config cfg;Sample sample;
    Bar bar{parent,{}, {},96,true};
    for(auto edge:{Edge::Bottom,Edge::Left,Edge::Top,Edge::Right,Edge::Bottom}){
        bool side=edge==Edge::Left||edge==Edge::Right;
        assert(SetWindowPos(parent,nullptr,x+(edge==Edge::Right?1872:0),y+(edge==Edge::Bottom?1032:0),
                            side?48:1920,side?1080:48,SWP_NOZORDER|SWP_NOACTIVATE));
        overlay.sync(widget,cfg,bar);
        assert(!IsWindowVisible(widget)); // never show stale bounds on the new edge
        assert(GetWindowRect(parent,&bar.area));
        assert(taskbarEdge(bar.area,{x,y,x+1920,y+1080})==edge);
        bar.used={{bar.start()+(side?300:800),bar.end()}};
        auto expected=overlay.measure(cfg,sample,bar).bounds;
        overlay.paint(widget,cfg,sample,bar);
        RECT visible{};
        assert(IsWindowVisible(widget)&&GetWindowRect(widget,&visible)&&EqualRect(&expected,&visible));
        assert(GetWindowLongPtrW(widget,GWL_EXSTYLE)&WS_EX_TRANSPARENT);
    }
    bar.used={{bar.start(),bar.end()}};
    overlay.paint(widget,cfg,sample,bar);
    assert(!IsWindowVisible(widget));
    DestroyWindow(parent);
    std::cout<<"TaskMeter: live layered window followed all four edges.\n";
}
int main(int argc,char** argv){
    quickAndColors();
    if(argc==2&&std::string_view(argv[1])=="--quick")quickWindow();
    if(argc==2&&std::string_view(argv[1])=="--render")renderTransitions();
    adaptiveLayout();
    Config c; Sample s;
    {
        Config ordered;
        ordered.order={Network,Gpu,Ram,Cpu,CpuTemp,GpuTemp,Disk,Battery,Vram,Uptime};
        std::array<double,Count> heights;
        heights.fill(52);heights[0]=100;
        assert(dropIndex(heights,6,-25)==6);
        assert(dropIndex(heights,6,-27)==5);
        assert(dropIndex(heights,1,-49)==1);
        assert(dropIndex(heights,1,-51)==0);
        assert(dropIndex(heights,6,52)==7);
        assert(dropIndex(heights,6,-900)==0&&dropIndex(heights,6,900)==9);
        // Disk and battery moving upwards in succession, without losing any row.
        assert(moveMetric(ordered,6,5)&&moveMetric(ordered,7,4));
        const std::array<int,Count> expected{Network,Gpu,Ram,Cpu,Battery,CpuTemp,Disk,GpuTemp,Vram,Uptime};
        assert(ordered.order==expected);
        assert(!moveMetric(ordered,-1,2)&&!moveMetric(ordered,1,Count)&&!moveMetric(ordered,2,2));
        for(int from=0;from<Count;++from)for(int to=0;to<Count;++to){
            auto original=ordered;
            assert(moveMetric(ordered,from,to)==(from!=to));
            assert(ordered.order[to]==original.order[from]);
            moveMetric(ordered,to,from);
            assert(ordered.order==original.order&&ordered.enabled==original.enabled);
        }
    }
    {
        Config cfg; Sample frame;
        auto battery=[&](BYTE ac,BYTE flags,BYTE percent){
            SYSTEM_POWER_STATUS p{};
            p.ACLineStatus=ac;p.BatteryFlag=flags;p.BatteryLifePercent=percent;
            setBattery(frame,p);
            return reading(Battery,cfg,frame);
        };
        const BYTE charging=BATTERY_FLAG_HIGH|BATTERY_FLAG_CHARGING;
        auto g=battery(AC_LINE_ONLINE,charging,79);
        assert(frame.power==BatteryState::Charging&&g.a.label==L"BAT"&&g.a.value==L"79%");
        assert(g.a.color(cfg,false,0)==0x4ade80&&g.a.color(cfg,true,0)==0x08783a);
        assert(!g.a.networkRate()&&g.b.value==L"AC power"&&g.b.tone==LineTone::Normal);
        g=battery(AC_LINE_ONLINE,BATTERY_FLAG_HIGH,80);
        assert(frame.power==BatteryState::PluggedIn&&g.a.value==L"80%"&&g.b.value==L"AC power");
        assert(g.a.color(cfg,false,0)==0xffffff&&g.a.color(cfg,true,0)==0x15191f);
        assert(battery(AC_LINE_ONLINE,charging,80).a.tone==LineTone::Charging);
        assert(battery(AC_LINE_ONLINE,charging,93).a.tone==LineTone::Charging);
        assert(battery(AC_LINE_ONLINE,charging,100).a.tone==LineTone::Battery);
        assert(battery(AC_LINE_ONLINE,0,50).a.tone==LineTone::Battery);
        g=battery(AC_LINE_OFFLINE,BATTERY_FLAG_LOW,12);
        assert(frame.power==BatteryState::OnBattery&&g.b.value==L"On battery");
        assert(g.a.color(cfg,false,0)==levelColor(2,false));
        cfg.smartColors=false;
        assert(reading(Battery,cfg,frame).a.color(cfg,false,0)==0xffffff);
        assert(battery(AC_LINE_UNKNOWN,charging,79).a.tone==LineTone::Battery);
        assert(battery(AC_LINE_ONLINE,BATTERY_FLAG_UNKNOWN,80).a.value==L"N/A");
        assert(battery(AC_LINE_ONLINE,BATTERY_FLAG_NO_BATTERY,0).b.value.empty());
        assert(battery(AC_LINE_ONLINE,charging,255).a.value==L"N/A");
        cfg.compact=true;cfg.enabled.fill(false);cfg.enabled[Battery]=true;
        battery(AC_LINE_ONLINE,charging,57);
        auto compact=groups(cfg,frame);
        assert(compact.size()==2&&compact[0].a.tone==LineTone::Charging&&compact[1].a.value==L"AC power");
        auto net=reading(Network,cfg,frame);
        assert(net.a.networkRate()&&net.a.color(cfg,false,0)==accents[cfg.upload]);
        assert(net.b.networkRate()&&net.b.color(cfg,false,0)==accents[cfg.download]);
    }
    assert(c.locked);
    assert(!c.askSensors);
    assert(intelDegrees(100u<<16,0x80000000u|(35u<<16),true)==65);
    assert(intelDegrees(100u<<16,30u<<16,false)==70);
    assert(intelDegrees(100u<<16,30u<<16,true)==-1);
    assert(intelDegrees(0,30u<<16,false)==-1);
    assert(intelDegrees(100u<<16,0,false)==-1);
    assert(acerValue(62u<<8,false)==62);
    assert(acerValue(3600u<<8,true)==3600);
    assert(acerValue(0xff00,false)==-1&&acerValue(0x2201,false)==-1);
    ThermalLink monitor,helper;
    assert(monitor.connect(GetCurrentProcessId(),true));
    assert(helper.connect(GetCurrentProcessId(),false));
    monitor.setMode(SensorMode::Run);
    assert(helper.mode()==SensorMode::Run);
    ThermalData frame;frame.tick=100;frame.coreCount=2;frame.cores[0]=53;frame.cores[1]=57;
    assert(frame.preferred()==57);
    frame.acerCpu=59;assert(frame.preferred()==59);
    frame.package=62;helper.publish(frame);
    assert(monitor.latest(120).preferred()==62);
    assert(!monitor.latest(5000).hasReading());
    monitor.setMode(SensorMode::Pause);
    frame.package=75;helper.publish(frame);
    assert(monitor.latest(130).package==62);
    monitor.setMode(SensorMode::Stop);
    assert(!monitor.latest(150).hasReading());
    RECT screen{0,0,1920,1080};
    assert(fillsMonitor(screen,screen));
    assert(!fillsMonitor({531,142,1389,1032},screen)); // Start menu
    assert(!fillsMonitor({-8,-8,1928,1040},screen));   // Maximized desktop app
    assert(!fillsMonitor({1920,0,3840,1200},screen));  // Separate monitor
    BarCache cache;
    Bar bar{HWND(1),{0,1032,1920,1080},{{562,1139}},96,true};
    auto miss=bar;miss.valid=false;miss.used.clear();
    cache.update(bar,100);
    cache.update(miss,3200);
    assert(cache.current.valid&&cache.current.used==bar.used);
    cache.update(miss,6200);
    assert(!cache.current.valid);
    cache.update(bar,7000);
    auto moved=miss;moved.area.top=1024;
    cache.update(moved,7300);
    assert(!cache.current.valid);
    cache.update(bar,8000);
    auto recreated=miss;recreated.window=HWND(2);
    cache.update(recreated,8200);
    assert(!cache.current.valid);
    assert(groups(c,s).size()==4);
    auto g=groups(c,s);
    assert(g[1].a.label==L"CPU" && g[1].b.label==L"GPU");
    assert(g[1].a.value==L"N/A"&&g[1].b.value==L"N/A");
    assert(g[2].b.value==L"N/A");
    assert(memoryUsage(s)==L"N/A"&&g[3].b.value==L"N/A");
    constexpr uint64_t mib=1024ull*1024;
    constexpr uint64_t usable=(16*1024-296)*mib;
    setMemory(s,usable,3994*mib);
    assert(memoryUsage(s)==L"11.8 / 15.7 GB");
    assert(reading(Ram,c,s).a.value==L"75%"&&reading(Ram,c,s).b.value==L"11.8 GB");
    setMemory(s,usable,usable);
    assert(s.memory==0&&s.memoryGB==0);
    setMemory(s,usable,0);
    assert(s.memory==100&&s.memoryGB==s.totalGB);
    setMemory(s,0,0);
    assert(memoryUsage(s)==L"N/A"&&reading(Ram,c,s).a.value==L"N/A");
    setMemory(s,usable,usable+1);
    assert(s.memory<0);
    // Compare against the shell's localized formatting, including truncation at 34.68 GB.
    s.drive=c.drive;
    s.capacityBytes=257ull*1024*mib;
    for(uint64_t bytes:{37239640064ull,111696343040ull,1023*mib,0ull}){
        wchar_t expected[64]{};
        assert(StrFormatByteSizeW(bytes,expected,64));
        s.freeBytes=bytes;
        assert(reading(Disk,c,s).b.value==expected);
    }
    s.disk=51;
    s.drive=c.drive+1;
    assert(reading(Disk,c,s).a.value==L"N/A"&&reading(Disk,c,s).b.value==L"N/A");
    assert(speed(125000,false)==L"1.0 Mbps");
    assert(speed(125000,true)==L"125 kB/s");
    assert(speed(0,true)==L"0 B/s");
    assert(speed(1000000000,true)==L"1.0 GB/s");
    assert(number(56,L"°C")==L"56°C");
    c.compact=true;assert(groups(c,s).size()==8);
    c.enabled.fill(false);assert(groups(c,s).empty());
    c.order.fill(2);c.drive=-1;c.size=123;c.rate=8;c.offset=-30;c.upload=100;
    c.validate();
    assert(c.order==Config{}.order&&c.drive==0&&c.size==18&&c.rate==4&&c.offset==0&&c.upload==6);
    std::vector<Space> used{{1651,1920},{562,1139},{600,650}};
    assert(selectGap(used,0,1920,400,false)==Space(0,562));
    assert(selectGap(used,0,1920,400,true)==Space(1139,1651));
    assert(selectGap(used,0,1920,600,true)==Space(0,562));
    assert(selectGap({{0,500}},0,500,100,true)==Space());
    assert(selectGap({},-1920,0,320,true)==Space(-1920,0));
    assert(selectGap({{0,100},{80,160}},0,200,30,false)==Space(160,200));
    std::cout<<"TaskMeter: thermal, IPC, reorder, battery, metric, unit, configuration and adaptive layout tests passed.\n";
}
