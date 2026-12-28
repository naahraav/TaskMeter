#include <winsock2.h>
#include <ws2tcpip.h>
#include "hardware.h"
#include <iphlpapi.h>
#include <pdh.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <map>

namespace tmeter {
using Microsoft::WRL::ComPtr;
static uint64_t ticks(FILETIME f){return (uint64_t(f.dwHighDateTime)<<32)|f.dwLowDateTime;}

struct Nvidia {
    HMODULE dll=nullptr;
    void* device=nullptr;
    ULONGLONG retry=0;
    struct Usage {unsigned gpu,memory;};
    struct Memory {uint64_t total,free,used;};
    template<class... A> int call(const char* name,A... args){
        auto f=reinterpret_cast<int(__cdecl*)(A...)>(GetProcAddress(dll,name));
        return f?f(args...):-1;
    }
    ~Nvidia(){close();}
    void close(){
        if(dll){call("nvmlShutdown");FreeLibrary(dll);}
        dll=nullptr;device=nullptr;
    }
    void sample(Sample& s){
        if(!device){
            if(s.stamp<retry) return;
            retry=s.stamp+60000;
            dll=LoadLibraryExW(L"nvml.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!dll) return;
            if(call("nvmlInit_v2")||call("nvmlDeviceGetHandleByIndex_v2",0u,&device)){
                close();return;
            }
        }
        Usage usage{}; Memory mem{}; unsigned deg=0; char name[96]{};
        if(!call("nvmlDeviceGetName",device,+name,96u))
            MultiByteToWideChar(CP_UTF8,0,name,-1,s.gpuName,96);
        else {close();return;}
        if(!call("nvmlDeviceGetTemperature",device,0u,&deg)&&deg<140) s.gpuTemp=deg;
        if(!call("nvmlDeviceGetUtilizationRates",device,&usage)) s.gpu=usage.gpu;
        if(!call("nvmlDeviceGetMemoryInfo",device,&mem)&&mem.total){
            s.vram=100.*mem.used/mem.total;s.vramGB=mem.used/GB;s.totalVram=mem.total/GB;
        }
    }
};
// Query an existing local hardware monitor. ACPI thermal zones are not CPU package readings.
struct CpuThermometer {
    ComPtr<IWbemServices> service;
    ULONGLONG next=0;
    double cached=-1;
    wstring source;
    void read(Sample& s){
        if(s.stamp>=next){
            next=s.stamp+30000;
            cached=-1;source.clear();
            if(!service){
                ComPtr<IWbemLocator> loc;
                if(SUCCEEDED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&loc)))){
                    for(auto path:{L"ROOT\\LibreHardwareMonitor",L"ROOT\\OpenHardwareMonitor"}){
                        BSTR ns=SysAllocString(path);
                        auto hr=loc->ConnectServer(ns,nullptr,nullptr,nullptr,0,nullptr,nullptr,&service);
                        SysFreeString(ns);
                        if(SUCCEEDED(hr)) break;
                    }
                }
            }
            if(service){
                ComPtr<IEnumWbemClassObject> list;
                BSTR lang=SysAllocString(L"WQL"),query=SysAllocString(L"SELECT Name,Value,Identifier FROM Sensor WHERE SensorType='Temperature'");
                HRESULT hr=service->ExecQuery(lang,query,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&list);
                SysFreeString(lang);SysFreeString(query);
                if(SUCCEEDED(hr)){
                    ULONG n=0;
                    for(;;){
                        ComPtr<IWbemClassObject> item;
                        if(list->Next(200,1,&item,&n)!=WBEM_S_NO_ERROR||!n) break;
                        VARIANT id{},label{},v{};
                        item->Get(L"Identifier",0,&id,nullptr,nullptr);
                        item->Get(L"Name",0,&label,nullptr,nullptr);
                        item->Get(L"Value",0,&v,nullptr,nullptr);
                        if(id.vt==VT_BSTR && wcsstr(id.bstrVal,L"cpu/") && label.vt==VT_BSTR &&
                           v.vt!=VT_NULL && v.vt!=VT_EMPTY && SUCCEEDED(VariantChangeType(&v,&v,0,VT_R8))){
                            wstring name=label.bstrVal;
                            bool package=name.find(L"Package")!=wstring::npos||name.find(L"Tctl")!=wstring::npos;
                            if(v.dblVal>0&&v.dblVal<140&&(package||(source!=L"CPU Package"&&v.dblVal>cached))){
                                cached=v.dblVal;source=package?L"CPU Package":L"Hottest CPU sensor";
                            }
                        }
                        VariantClear(&id);VariantClear(&label);VariantClear(&v);
                    }
                }
                if(cached<0) service.Reset(); else next=s.stamp+1000;
            }
        }
        s.cpuTemp=cached;
        wcscpy_s(s.cpuSource,source.c_str());
    }
};
struct Hardware::State {
    std::map<uint64_t,std::pair<uint64_t,uint64_t>> counters;
    uint64_t lastNet=0, idle=0, total=0;
    PDH_HQUERY query=nullptr;
    PDH_HCOUNTER disk=nullptr;
    int drive=-1;
    Nvidia gpu;
    CpuThermometer thermometer;
    ~State(){if(query) PdhCloseQuery(query);}
    void network(Sample& s){
        MIB_IF_TABLE2* table=nullptr;
        if(GetIfTable2(&table)!=NO_ERROR) return;
        decltype(counters) current;
        double up=0,down=0;
        bool ok=false;
        for(ULONG i=0;i<table->NumEntries;++i){
            auto& row=table->Table[i];
            if(row.OperStatus!=IfOperStatusUp || !row.InterfaceAndOperStatusFlags.HardwareInterface ||
               row.Type==IF_TYPE_SOFTWARE_LOOPBACK || row.Type==IF_TYPE_TUNNEL) continue;
            auto key=row.InterfaceLuid.Value;
            current[key]={row.OutOctets,row.InOctets};
            if(auto it=counters.find(key);it!=counters.end()){
                auto [oldOut,oldIn]=it->second;
                if(row.OutOctets>=oldOut && row.InOctets>=oldIn){
                    up+=double(row.OutOctets-oldOut);down+=double(row.InOctets-oldIn);ok=true;
                }
            }
        }
        FreeMibTable(table);
        if(lastNet&&s.stamp>lastNet&&ok){
            s.up=up*1000./(s.stamp-lastNet);s.down=down*1000./(s.stamp-lastNet);
        }
        counters.swap(current);lastNet=s.stamp;
    }
    void storage(Sample& s,int id){
        wstring volume=wstring(1,wchar_t('A'+id))+L":";
        auto root=volume+L"\\";
        s.drive=id;
        ULARGE_INTEGER free{},capacity{};
        if(GetDriveTypeW(root.c_str())!=DRIVE_FIXED) return;
        if(GetDiskFreeSpaceExW(root.c_str(),&free,&capacity,nullptr)){
            s.freeBytes=free.QuadPart;
            s.capacityBytes=capacity.QuadPart;
        }
        if(id!=drive){
            drive=id;
            if(query)PdhCloseQuery(query);
            disk=nullptr;query=nullptr;
            if(!PdhOpenQueryW(nullptr,0,&query))
                PdhAddEnglishCounterW(query,(L"\\LogicalDisk("+volume+L")\\% Idle Time").c_str(),0,&disk);
        }
        PDH_FMT_COUNTERVALUE val{};
        if(disk&&!PdhCollectQueryData(query)&&!PdhGetFormattedCounterValue(disk,PDH_FMT_DOUBLE,nullptr,&val)&&val.CStatus<=1)
            s.disk=std::clamp(100.-val.doubleValue,0.,100.);
    }
};
Hardware::Hardware():state(std::make_unique<State>()){}
Hardware::~Hardware()=default;
Sample Hardware::read(const Config& c,ThermalLink* sensors){
    auto& old=*state;Sample s;
    s.stamp=GetTickCount64();s.uptime=s.stamp/1000;
    FILETIME i,k,u;
    if(GetSystemTimes(&i,&k,&u)){
        auto all=ticks(k)+ticks(u);
        if(old.total && all>old.total)
            s.cpu=std::clamp(100.-100.*(ticks(i)-old.idle)/(all-old.total),0.,100.);
        old.idle=ticks(i);old.total=all;
    }
    MEMORYSTATUSEX m{sizeof(m)};
    if(GlobalMemoryStatusEx(&m)) setMemory(s,m.ullTotalPhys,m.ullAvailPhys);
    SYSTEM_POWER_STATUS p{};
    if(GetSystemPowerStatus(&p))setBattery(s,p);
    old.network(s);old.storage(s,c.drive);
    if(c.nvidia) old.gpu.sample(s);else old.gpu.close();
    if(c.cpuSensor){
        if(sensors)s.thermal=sensors->latest(GetTickCount64());
        if(s.thermal.hasReading()){
            s.cpuTemp=s.thermal.preferred();
            wcscpy_s(s.cpuSource,s.thermal.package>=0?L"Intel CPU Package":
                s.thermal.acerCpu>=0?L"Acer CPU sensor":L"Hottest Intel core");
        }else old.thermometer.read(s);
    }
    return s;
}
}
