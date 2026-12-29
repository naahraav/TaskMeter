#include "model.h"
#include <nlohmann/json.hpp>
#include <shlobj.h>
#include <fstream>
#include <iterator>

namespace tmeter {
using json=nlohmann::json;
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Config,order,enabled,shown,bytes,dividers,transparent,locked,
    nvidia,cpuSensor,compact,autoContrast,warnCpu,warnGpu,warnRam,warnDisk,warnBattery,
    drive,position,offset,vertical,gap,font,size,weight,theme,rate,upload,download,text,background,
    maxCpu,maxGpu,maxRam,minDisk,minBattery,display,askSensors,
    sidePosition,sideOffset,sideGap,sideSize,sideDividers,sideDetails,trayAction,smartColors,colorLimits)

fs::path configPath(){
    PWSTR path=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path))) return {};
    auto p=fs::path(path)/L"TaskMeter"/L"settings.json";
    CoTaskMemFree(path);
    return p;
}
void Config::validate(){
    auto sorted=order;
    std::sort(sorted.begin(),sorted.end());
    if(sorted!=Config{}.order) order=Config{}.order;
    auto limit=[](int& x,int a,int b){x=std::clamp(x,a,b);};
    limit(drive,0,25); limit(position,0,1); limit(offset,0,600); limit(vertical,-8,8);
    limit(gap,4,36); limit(font,0,4); limit(size,9,18); limit(weight,0,2);
    limit(sidePosition,0,1);limit(sideOffset,0,600);limit(sideGap,4,36);limit(sideSize,9,18);
    if(trayAction<ShowQuick||trayAction>ShowSettings)trayAction=ShowQuick;
    for(size_t i=0;i<colorLimits.size();++i){
        auto& a=colorLimits[i];
        bool ordered=rules[i].low?(a[0]>a[1]&&a[1]>a[2]):(a[0]<a[1]&&a[1]<a[2]);
        if(!ordered||std::min(a[0],a[2])<0||std::max(a[0],a[2])>rules[i].maximum)
            a=rules[i].limits;
    }
    limit(theme,0,2); limit(rate,0,4);
    for(int* i:{&upload,&download,&text,&background}) limit(*i,0,6);
    limit(display,0,999);limit(maxCpu,40,110);limit(maxGpu,40,110);limit(maxRam,10,100);
    limit(minDisk,1,500);limit(minBattery,1,90);
}
Config Config::read(){
    try{
        std::ifstream f(configPath());
        if(!f) return {};
        auto c=json::parse(f).get<Config>(); c.validate(); return c;
    }catch(...){return {};}
}
bool Config::save() const {
    try{
        auto p=configPath(); if(p.empty()) return false;
        fs::create_directories(p.parent_path());
        auto tmp=p; tmp+=L"."+to_wstring(GetCurrentProcessId())+L".tmp";
        std::ofstream f(tmp,std::ios::trunc);
        f<<json(*this).dump(2)<<'\n';
        f.close();
        return f&&MoveFileExW(tmp.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    }catch(...){return false;}
}
constexpr auto runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startup(){
    DWORD n=0;
    return RegGetValueW(HKEY_CURRENT_USER,runKey,L"TaskMeter",RRF_RT_REG_SZ,nullptr,nullptr,&n)==ERROR_SUCCESS;
}
bool setStartup(bool enable){
    if(!enable){
        auto e=RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,L"TaskMeter");
        return e==ERROR_SUCCESS||e==ERROR_FILE_NOT_FOUND;
    }
    auto line=L"\""+(folder()/L"TaskMeter.exe").wstring()+L"\" --background";
    return RegSetKeyValueW(HKEY_CURRENT_USER,runKey,L"TaskMeter",REG_SZ,line.c_str(),DWORD((line.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
}
