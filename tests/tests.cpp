#include "../src/taskbar.h"
#include "../src/reorder.h"
#include <cassert>
#include <iostream>
using namespace tmeter;
int main(){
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
        assert(g.a.color(cfg,false,0)==0xffffff);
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
    std::cout<<"TaskMeter: thermal, IPC, reorder, battery, metric, unit, configuration and placement tests passed.\n";
}
