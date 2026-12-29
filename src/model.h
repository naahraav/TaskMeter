#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
#include <filesystem>
#include <shellapi.h>
#include <shlwapi.h>
#include "thermal.h"

namespace tmeter {
using std::wstring;
using std::to_wstring;
namespace fs = std::filesystem;
inline constexpr wchar_t HostClass[] = L"TaskMeter.Monitor.v1";
inline constexpr wchar_t SettingsClass[] = L"TaskMeter.Settings.Events.v1";
inline constexpr UINT Reload = WM_APP+24, Navigate = WM_APP+25, SampleReady = WM_APP+26;
inline constexpr double GB=1073741824.;
enum Page { Home, Metrics, Layout, Typography, Appearance, Sensors, Notifications, System, About, PageCount };
enum Metric { Network, CpuTemp, GpuTemp, Ram, Disk, Battery, Cpu, Gpu, Vram, Uptime, Count };
inline constexpr const wchar_t* names[] = {L"Network speed",L"CPU temperature",L"GPU temperature",L"Memory",L"Disk activity and free space",L"Battery",L"CPU usage",L"GPU usage",L"Video memory",L"Uptime"};
inline constexpr const wchar_t* fonts[] = {L"Segoe UI Variable Text", L"Segoe UI", L"Consolas",L"Arial",L"Cascadia Mono"};
inline constexpr int rates[] = {500,1000,2000,5000,10000};
inline constexpr unsigned accents[] = {0x70d5ff,0x6ee7b7,0xffba73,0xcca7ff,0xff8fa8,0xffffff,0x222222};
struct Config {
    std::array<int,Count> order{0,1,2,3,4,5,6,7,8,9};
    std::array<bool,Count> enabled{true,true,true,true,true};
    bool shown=true, bytes=false, dividers=true, transparent=true;
    bool locked=true,askSensors=false;
    bool nvidia=true, cpuSensor=true, compact=false, autoContrast=true;
    bool warnCpu=false, warnGpu=false, warnRam=false, warnDisk=false, warnBattery=false;
    int drive=2, position=0, offset=12, vertical=0, gap=12, font=0, size=12, weight=1;
    int sidePosition=0, sideOffset=6, sideGap=6, sideSize=12;
    bool sideDividers=true, sideDetails=false;
    int theme=0, rate=1, upload=1, download=0, text=5, background=6, display=0;
    int maxCpu=90, maxGpu=85, maxRam=90, minDisk=10, minBattery=15;
    void validate();
    bool save() const;
    static Config read();
};
fs::path configPath();
bool startup();
bool setStartup(bool enable);

inline fs::path folder(){
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr,path,32768);
    return fs::path(path).parent_path();
}
inline bool launch(const wchar_t* exe,const wstring& args=L""){
    auto path=folder()/exe;
    return (INT_PTR)ShellExecuteW(nullptr,L"open",path.c_str(),args.c_str(),nullptr,SW_SHOWNORMAL)>32;
}
inline DWORD requestSensors(HWND owner){
    auto exe=folder()/L"TaskMeter.Sensors.exe";
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.hwnd=owner;info.lpVerb=L"runas";info.lpFile=exe.c_str();
    info.fMask=SEE_MASK_FLAG_NO_UI|SEE_MASK_NOASYNC;
    info.nShow=SW_HIDE;
    if(ShellExecuteExW(&info))return ERROR_SUCCESS;
    return GetLastError();
}
inline bool light(const Config& c, bool systemSettings=false){
    if(c.theme) return c.theme==2;
    DWORD value=0, size=sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        systemSettings?L"AppsUseLightTheme":L"SystemUsesLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size);
    return value!=0;
}
struct DisplayBar {int id; HWND window; wstring title;};
inline std::vector<DisplayBar> taskbars(){
    std::vector<DisplayBar> result{{0,FindWindowW(L"Shell_TrayWnd",nullptr),L"Primary display"}};
    HWND h=nullptr;
    while((h=FindWindowExW(nullptr,h,L"Shell_SecondaryTrayWnd",nullptr))){
        MONITORINFOEXW info{};info.cbSize=sizeof(info);
        if(!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONULL),&info))continue;
        const auto& r=info.rcMonitor;
        const auto* digits=wcspbrk(info.szDevice,L"0123456789");
        if(!digits)continue;
        int id=_wtoi(digits);
        result.push_back({id,h,L"Display "+to_wstring(id)+L"  ·  "+to_wstring(r.right-r.left)+L" × "+to_wstring(r.bottom-r.top)});
    }
    return result;
}
inline HWND taskbarFor(int id){
    if(id) for(auto& d:taskbars()) if(d.id==id)return d.window;
    return FindWindowW(L"Shell_TrayWnd",nullptr);
}
enum class Edge { Bottom, Top, Left, Right };
inline bool isSide(const RECT& r){return r.bottom-r.top>r.right-r.left;}
inline Edge taskbarEdge(const RECT& r,const RECT& screen){
    if(isSide(r))return r.left-screen.left<=screen.right-r.right?Edge::Left:Edge::Right;
    return r.top-screen.top<=screen.bottom-r.bottom?Edge::Top:Edge::Bottom;
}
inline Edge currentEdge(int display){
    auto hwnd=taskbarFor(display);
    RECT r{};MONITORINFO m{sizeof(m)};
    if(!hwnd||!GetWindowRect(hwnd,&r)||!GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&m))
        return Edge::Bottom;
    return taskbarEdge(r,m.rcMonitor);
}
enum class BatteryState : uint8_t { Unknown, OnBattery, PluggedIn, Charging };
struct Sample {
    double up=-1, down=-1, cpu=-1, gpu=-1, cpuTemp=-1, gpuTemp=-1;
    double memory=-1, memoryGB=-1, disk=-1, battery=-1;
    int drive=-1;
    uint64_t freeBytes=0, capacityBytes=0;
    double vram=-1, vramGB=-1, totalGB=-1, totalVram=-1;
    uint64_t uptime=0, stamp=0;
    BatteryState power=BatteryState::Unknown;
    bool paused=false;
    wchar_t gpuName[96]{}, cpuSource[64]{};
    ThermalData thermal;
};
inline void setBattery(Sample& s,const SYSTEM_POWER_STATUS& p){
    s.battery=-1;
    s.power=BatteryState::Unknown;
    if(p.BatteryLifePercent>100||p.BatteryFlag==BATTERY_FLAG_UNKNOWN||
       (p.BatteryFlag&BATTERY_FLAG_NO_BATTERY))return;
    s.battery=p.BatteryLifePercent;
    if(p.ACLineStatus==AC_LINE_OFFLINE)s.power=BatteryState::OnBattery;
    if(p.ACLineStatus==AC_LINE_ONLINE){
        // Firmware may stop charging at a configured limit while AC remains online.
        bool charging=(p.BatteryFlag&BATTERY_FLAG_CHARGING)&&s.battery<100;
        s.power=charging?BatteryState::Charging:BatteryState::PluggedIn;
    }
}
inline void setMemory(Sample& s,uint64_t total,uint64_t available){
    if(!total||available>total){s.totalGB=s.memoryGB=s.memory=-1;return;}
    // Windows reports usable physical memory, excluding hardware reservations.
    const auto used=total-available;
    s.totalGB=total/GB;
    s.memoryGB=used/GB;
    s.memory=100.*used/total;
}
// Only plain values cross processes. Lock briefly, never block hardware polling on UI work.
class Channel {
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\TaskMeter.SampleLock.4");
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(Sample),L"Local\\TaskMeter.Sample.4");
    Sample* data=map?static_cast<Sample*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,sizeof(Sample))):nullptr;
public:
    void transfer(Sample& value,bool write){
        if(!data || !lock) return;
        DWORD r=WaitForSingleObject(lock,10);
        if(r!=WAIT_OBJECT_0 && r!=WAIT_ABANDONED) return;
        if(write) *data=value;
        else if(data->stamp) {
            value=*data;
            value.gpuName[95]=value.cpuSource[63]=0;
            value.thermal.coreCount=std::clamp(value.thermal.coreCount,0,maxCores);
        }
        ReleaseMutex(lock);
    }
    ~Channel(){if(data) UnmapViewOfFile(data); if(map) CloseHandle(map); if(lock) CloseHandle(lock);}
};
inline wstring number(double x, const wchar_t* unit=L"", int decimals=0){
    if(!(x>=0) || !std::isfinite(x)) return L"N/A";
    wchar_t s[64]{};
    swprintf_s(s,L"%.*f%s",decimals,x,unit);
    return s;
}
inline wstring memoryUsage(const Sample& s){
    if(s.totalGB<=0||s.memoryGB<0)return L"N/A";
    return number(s.memoryGB,L"",1)+L" / "+number(s.totalGB,L" GB",1);
}
inline wstring diskSize(uint64_t bytes){
    wchar_t text[64]{};
    if(FAILED(StrFormatByteSizeEx(bytes,SFBS_FLAGS_TRUNCATE_UNDISPLAYED_DECIMAL_DIGITS,text,64)))return L"N/A";
    return text;
}
inline wstring speed(double rate,bool bytes){
    if(rate<0) return L"—";
    if(!bytes) rate*=8;
    int i=0;
    while(rate>=999.95 && i<4){rate/=1000; ++i;}
    return number(rate,L"",i&&rate<100?1:0)+L" "+std::array{L"",L"k",L"M",L"G",L"T"}[i]+(bytes?L"B/s":L"bps");
}
enum class LineTone { Normal, Upload, Download, Battery, Charging };
struct Line {
    wstring label, value;
    LineTone tone=LineTone::Normal;
    bool networkRate() const {return tone==LineTone::Upload||tone==LineTone::Download;}
    unsigned color(const Config& c,bool bright,unsigned normal) const {
        if(tone==LineTone::Charging)return bright?0x08783a:0x4ade80;
        if(tone==LineTone::Battery)return bright?0x15191f:0xffffff;
        if(!networkRate())return normal;
        unsigned rgb=accents[tone==LineTone::Upload?c.upload:c.download];
        return bright&&c.autoContrast?(rgb>>1)&0x7f7f7f:rgb;
    }
};
struct Group {Line a,b;};
inline Group reading(int id,const Config& c,const Sample& s){
    switch(id){
        case Network: return {{L"↑",speed(s.up,c.bytes),LineTone::Upload},{L"↓",speed(s.down,c.bytes),LineTone::Download}};
        case CpuTemp:return {{L"CPU",number(s.cpuTemp,L"°C")},{}};
        case GpuTemp:return {{L"GPU",number(s.gpuTemp,L"°C")},{}};
        case Ram:return {{L"RAM",number(s.memory,L"%")},{L"Used",number(s.memoryGB,L" GB",1)}};
        case Disk:{
            // A drive switch can reach the UI before the first sample for that drive.
            const bool current=c.drive==s.drive;
            return {{L"Disk",number(current?s.disk:-1,L"%")},{wstring(1,wchar_t('A'+c.drive))+L":",
                    current&&s.capacityBytes?diskSize(s.freeBytes):L"N/A"}};
        }
        case Battery:{
            const auto tone=s.power==BatteryState::Charging?LineTone::Charging:LineTone::Battery;
            const auto source=s.power==BatteryState::Unknown?L"":s.power==BatteryState::OnBattery?L"On battery":L"AC power";
            return {{L"BAT",number(s.battery,L"%"),tone},{L"",source}};
        }
        case Cpu:return {{L"CPU",number(s.cpu,L"%")},{}};
        case Gpu:return {{L"GPU",number(s.gpu,L"%")},{}};
        case Vram:return {{L"VRAM",number(s.vram,L"%")},{L"Used",number(s.vramGB,L" GB",1)}};
        case Uptime:return {{L"Up",to_wstring(s.uptime/3600)+L"h "+to_wstring(s.uptime/60%60)+L"m"},{}};
        default:return {};
    }
}
inline std::vector<Group> groups(const Config& c,const Sample& s){
    std::vector<Group> out;
    for(int id:c.order) if(c.enabled[id]){
        auto g=reading(id,c,s);
        if(c.compact){
            out.push_back({g.a,{}});
            if(!g.b.value.empty()) out.push_back({g.b,{}});
        }else if(!out.empty()&&out.back().b.value.empty()&&g.b.value.empty()){
            out.back().b=g.a;
        }else out.push_back(g);
    }
    return out;
}
using Space=std::pair<int,int>;
// Return the preferred free segment, or the widest segment for a partial view.
inline Space selectGap(std::vector<Space> used,int left,int right,int required,bool preferRight){
    std::sort(used.begin(),used.end());
    std::vector<Space> gaps;
    for(auto [a,b]:used){
        if(a>left) gaps.emplace_back(left,std::min(right,a));
        left=std::max(left,b);
        if(left>=right) break;
    }
    if(left<right) gaps.emplace_back(left,right);
    if(preferRight) std::reverse(gaps.begin(),gaps.end());
    Space best{};
    for(auto gap:gaps){
        int width=gap.second-gap.first;
        if(width>=required) return gap;
        if(width>best.second-best.first) best=gap;
    }
    return best;
}
}
