#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <string>
#include <cstdint>
#include <type_traits>

namespace tmeter {
inline constexpr int maxCores=64;
struct ThermalData {
    ULONGLONG tick=0;
    int package=-1,acerCpu=-1,coreCount=0;
    int cpuFan=-1,gpuFan=-1;
    std::array<int,maxCores> cores{};
    bool hasReading()const{return package>=0||acerCpu>=0||hottest()>=0;}
    int hottest() const{
        int high=-1;
        for(int i=0;i<std::clamp(coreCount,0,maxCores);++i)if(cores[i]>0&&cores[i]<=130)high=std::max(high,cores[i]);
        return high;
    }
    int preferred()const{return package>=0?package:acerCpu>=0?acerCpu:hottest();}
    bool fresh(ULONGLONG now)const{return tick&&tick<=now&&now-tick<=4500;}
};
inline int intelDegrees(uint64_t target,uint64_t thermal,bool core){
    int tj=int((target>>16)&0xff);
    if(tj<50||tj>130 || thermal==0 || (core&&!(thermal&(1ull<<31))))return -1;
    int t=tj-int((thermal>>16)&0x7f);
    return t>0?t:-1;
}
inline int acerValue(uint64_t word,bool fan){
    if(word&0xff)return -1;
    int value=int((word>>8)&0xffff);
    if(fan)return value<20000?value:-1;
    return value>0&&value<=130?value:-1;
}
enum class SensorMode : LONG { Stop, Run, Pause };
struct ThermalBlock {
    LONG mode;
    ThermalData data;
};
static_assert(std::is_trivially_copyable_v<ThermalBlock>);

// The standard user monitor owns the section and the lifecycle. The helper
// consumes only a mode flag. No commands, paths or register IDs cross this link.
class ThermalLink {
    HANDLE map=nullptr,lock=nullptr;
    ThermalBlock* block=nullptr;
    bool enter(){
        if(!block||!lock)return false;
        DWORD r=WaitForSingleObject(lock,30);
        return r==WAIT_OBJECT_0||r==WAIT_ABANDONED;
    }
public:
    ThermalLink()=default;
    ThermalLink(const ThermalLink&)=delete;
    ThermalLink& operator=(const ThermalLink&)=delete;
    bool connect(DWORD pid,bool owner){
        const auto base=L"Local\\TaskMeter.Cpu.v1."+std::to_wstring(pid);
        const auto guard=base+L".Lock";
        lock=owner?CreateMutexW(nullptr,FALSE,guard.c_str()):OpenMutexW(SYNCHRONIZE|MUTEX_MODIFY_STATE,FALSE,guard.c_str());
        if(!lock)return false;
        map=owner?CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(ThermalBlock),base.c_str()):
            OpenFileMappingW(FILE_MAP_WRITE,FALSE,base.c_str());
        if(!map)return false;
        block=static_cast<ThermalBlock*>(MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(ThermalBlock)));
        if(owner&&enter()){*block={};ReleaseMutex(lock);}
        return block!=nullptr;
    }
    void setMode(SensorMode mode){
        if(!enter())return;
        block->mode=static_cast<LONG>(mode);
        if(mode==SensorMode::Stop)block->data={};
        ReleaseMutex(lock);
    }
    SensorMode mode(){
        if(!enter())return SensorMode::Pause;
        auto m=static_cast<SensorMode>(block->mode);
        ReleaseMutex(lock);
        return m;
    }
    void publish(const ThermalData& input){
        if(!enter())return;
        if(block->mode==static_cast<LONG>(SensorMode::Run))block->data=input;
        ReleaseMutex(lock);
    }
    ThermalData latest(ULONGLONG now){
        ThermalData d;
        if(enter()){d=block->data;ReleaseMutex(lock);}
        if(!d.fresh(now))return {};
        d.coreCount=std::clamp(d.coreCount,0,maxCores);
        if(d.package<1||d.package>130)d.package=-1;
        if(d.acerCpu<1||d.acerCpu>130)d.acerCpu=-1;
        return d;
    }
    ~ThermalLink(){
        if(block)UnmapViewOfFile(block);
        if(map)CloseHandle(map);
        if(lock)CloseHandle(lock);
    }
};
}
