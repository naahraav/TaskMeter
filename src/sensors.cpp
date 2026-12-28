#include "thermal.h"
#include <intrin.h>
#include <shlobj.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <vector>
#include <string>
#include <array>

namespace {
using namespace tmeter;
using Microsoft::WRL::ComPtr;

struct Intel {
    HMODULE dll=nullptr;
    HANDLE device=nullptr;
    using Open=HRESULT(WINAPI*)(PHANDLE);
    using Load=HRESULT(WINAPI*)(HANDLE,const UCHAR*,SIZE_T);
    using Execute=HRESULT(WINAPI*)(HANDLE,PCSTR,const ULONG64*,SIZE_T,PULONG64,SIZE_T,PSIZE_T);
    using Close=HRESULT(WINAPI*)(HANDLE);
    Execute execute=nullptr;
    Close close=nullptr;
    std::vector<GROUP_AFFINITY> cores;
    bool packageSupported=false;
    bool ready=false;

    void init(){
        int cpu[4]{};
        __cpuid(cpu,0);
        if(cpu[0]<6||cpu[1]!=0x756e6547||cpu[3]!=0x49656e69||cpu[2]!=0x6c65746e)return;
        __cpuid(cpu,6);
        if(!(cpu[0]&1))return;
        packageSupported=(cpu[0]&(1<<6))!=0;
        PWSTR files=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64,0,nullptr,&files)))return;
        std::wstring path=std::wstring(files)+L"\\PawnIO\\PawnIOLib.dll";
        CoTaskMemFree(files);
        dll=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)return;
        auto open=reinterpret_cast<Open>(GetProcAddress(dll,"pawnio_open"));
        auto load=reinterpret_cast<Load>(GetProcAddress(dll,"pawnio_load"));
        execute=reinterpret_cast<Execute>(GetProcAddress(dll,"pawnio_execute"));
        close=reinterpret_cast<Close>(GetProcAddress(dll,"pawnio_close"));
        if(!open||!load||!execute||!close||FAILED(open(&device)))return;
        HRSRC r=FindResourceW(nullptr,MAKEINTRESOURCE(10),RT_RCDATA);
        if(!r)return;
        auto image=static_cast<const UCHAR*>(LockResource(LoadResource(nullptr,r)));
        if(!image||FAILED(load(device,image,SizeofResource(nullptr,r))))return;
        ready=true;

        DWORD bytes=0;
        GetLogicalProcessorInformationEx(RelationProcessorCore,nullptr,&bytes);
        std::vector<BYTE> buffer(bytes);
        if(!bytes||!GetLogicalProcessorInformationEx(RelationProcessorCore,
            reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()),&bytes))return;
        // One logical processor per physical core, including efficiency cores.
        for(DWORD offset=0;offset<bytes&&cores.size()<maxCores;){
            auto info=reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(buffer.data()+offset);
            if(!info->Size||info->Size>bytes-offset)break;
            if(info->Relationship==RelationProcessorCore && info->Processor.GroupCount){
                auto affinity=info->Processor.GroupMask[0];
                affinity.Mask&=~affinity.Mask+1;
                if(affinity.Mask)cores.push_back(affinity);
            }
            offset+=info->Size;
        }
    }
    ~Intel(){
        if(device&&close)close(device);
        if(dll)FreeLibrary(dll);
    }
    enum class Sensor : ULONG64 { Target=0x1A2, Package=0x1B1, Core=0x19C };
    uint64_t get(Sensor sensor) const{
        const ULONG64 input=static_cast<ULONG64>(sensor);
        ULONG64 output=0;
        SIZE_T count=0;
        if(!ready||FAILED(execute(device,"ioctl_read_msr",&input,1,&output,1,&count))||count!=1)return 0;
        return output;
    }
    void read(ThermalData& out)const{
        if(!ready)return;
        const auto target=get(Sensor::Target);
        if(packageSupported)out.package=intelDegrees(target,get(Sensor::Package),false);
        out.coreCount=static_cast<int>(cores.size());
        out.cores.fill(-1);
        for(int i=0;i<out.coreCount;++i){
            GROUP_AFFINITY original{};
            if(!SetThreadGroupAffinity(GetCurrentThread(),&cores[i],&original))continue;
            const auto tj=get(Sensor::Target);
            const auto status=get(Sensor::Core);
            SetThreadGroupAffinity(GetCurrentThread(),&original,nullptr);
            out.cores[i]=intelDegrees(tj,status,true);
        }
    }
};

struct Bstr {
    BSTR str=nullptr;
    explicit Bstr(const wchar_t* value):str(SysAllocString(value)){}
    ~Bstr(){SysFreeString(str);}
    operator BSTR()const{return str;}
};
struct Acer {
    ComPtr<IWbemServices> service;
    ComPtr<IWbemClassObject> input;
    Bstr method{L"GetGamingSysInfo"};
    std::wstring path;
    bool ready=false;
    void init(){
        wchar_t system[96]{};DWORD n=sizeof(system);
        if(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\BIOS",L"SystemManufacturer",
            RRF_RT_REG_SZ,nullptr,system,&n)!=ERROR_SUCCESS||_wcsnicmp(system,L"Acer",4)!=0)return;
        ComPtr<IWbemLocator> locator;
        if(FAILED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&locator))))return;
        Bstr ns(L"ROOT\\WMI"),name(L"AcerGamingFunction");
        if(FAILED(locator->ConnectServer(ns,nullptr,nullptr,nullptr,0,nullptr,nullptr,&service)))return;
        if(FAILED(CoSetProxyBlanket(service.Get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,
            RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE)))return;
        ComPtr<IWbemClassObject> cls,signature;
        if(FAILED(service->GetObject(name,0,nullptr,&cls,nullptr))||
           FAILED(cls->GetMethod(method,0,&signature,nullptr))||!signature||
           FAILED(signature->SpawnInstance(0,&input)))return;
        ComPtr<IEnumWbemClassObject> instances;
        if(FAILED(service->CreateInstanceEnum(name,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&instances)))return;
        ULONG returned=0;
        ComPtr<IWbemClassObject> instance;
        if(instances->Next(2000,1,&instance,&returned)!=WBEM_S_NO_ERROR||!returned)return;
        VARIANT v{};
        if(SUCCEEDED(instance->Get(L"__RELPATH",0,&v,nullptr,nullptr))&&v.vt==VT_BSTR)path=v.bstrVal;
        VariantClear(&v);
        ready=!path.empty();
    }
    int reading(int index){
        if(!ready)return -1;
        Bstr instance(path.c_str());
        VARIANT arg{};arg.vt=VT_I4;arg.lVal=1|(index<<8);
        if(FAILED(input->Put(L"gmInput",0,&arg,0)))return -1;
        ComPtr<IWbemClassObject> response;
        if(FAILED(service->ExecMethod(instance,method,0,nullptr,input.Get(),&response,nullptr))||!response)return -1;
        VARIANT value{};int result=-1;
        if(SUCCEEDED(response->Get(L"gmOutput",0,&value,nullptr,nullptr))&&value.vt!=VT_NULL&&value.vt!=VT_EMPTY&&
           SUCCEEDED(VariantChangeType(&value,&value,0,VT_UI8)))result=acerValue(value.ullVal,index!=1);
        VariantClear(&value);
        return result;
    }
};

int collect(HANDLE monitor,DWORD pid){
    ThermalLink link;
    if(!link.connect(pid,false))return 3;
    Intel intel;
    intel.init();
    Acer acer;
    acer.init();
    int failures=0;
    ULONGLONG fanDue=0;
    int cpuFan=-1,gpuFan=-1;
    do {
        const auto mode=link.mode();
        if(mode==SensorMode::Stop)break;
        if(mode!=SensorMode::Run)continue;
        ThermalData frame;
        intel.read(frame);
        if(frame.package<0)frame.acerCpu=acer.reading(1);
        if(GetTickCount64()>=fanDue){
            cpuFan=acer.reading(2);gpuFan=acer.reading(6);
            fanDue=GetTickCount64()+3000;
        }
        frame.cpuFan=cpuFan;frame.gpuFan=gpuFan;
        frame.tick=GetTickCount64();
        link.publish(frame);
        if(frame.hasReading())failures=0;
        else if(++failures>=8)return 4;
    }while(WaitForSingleObject(monitor,1000)==WAIT_TIMEOUT);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    HWND host=FindWindowW(L"TaskMeter.Monitor.v1",nullptr);
    DWORD pid=0;
    if(!host||!GetWindowThreadProcessId(host,&pid)||!pid)return 1;
    HANDLE monitor=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!monitor)return 1;
    wchar_t own[32768]{},other[32768]{};DWORD size=32768;
    if(!GetModuleFileNameW(nullptr,own,32768)||!QueryFullProcessImageNameW(monitor,0,other,&size))return 1;
    std::wstring expected(own);
    expected.resize(expected.find_last_of(L'\\')+1);expected+=L"TaskMeter.exe";
    if(_wcsicmp(other,expected.c_str()))return 1;
    auto unique=CreateMutexW(nullptr,FALSE,L"Local\\TaskMeter.CpuReader.1");
    if(!unique||GetLastError()==ERROR_ALREADY_EXISTS)return 2;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 1;
    int code=collect(monitor,pid);
    CoUninitialize();
    CloseHandle(monitor);CloseHandle(unique);return code;
}
