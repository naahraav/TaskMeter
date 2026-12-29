#pragma once
#include "taskbar.h"
#include <numeric>

namespace tmeter {
// The same one-dimensional layout runs along X for a horizontal taskbar
// and along Y for a vertical taskbar. Screen coordinates may be negative.
struct Track {
    int start=0,length=0,gap=0;
    size_t count=0;
};
inline Track fitTrack(const Bar& bar,const std::vector<int>& spans,int padding,int gap,
                      int minGap,int offset,bool preferEnd){
    if(spans.empty())return {};
    int slots=int(spans.size())-1;
    int total=std::accumulate(spans.begin(),spans.end(),padding*2)+slots*gap;
    auto [start,end]=selectGap(bar.used,bar.start(),bar.end(),total+offset,preferEnd);
    const int room=end-start;
    if(room<=0)return {};
    if(slots>0&&total>room){
        int shrink=std::min(std::max(0,gap-minGap),(total-room+slots-1)/slots);
        gap-=shrink;total-=slots*shrink;
    }
    auto n=spans.size();
    while(n&&total>room){
        --n;
        total-=spans[n]+(n?gap:0);
    }
    if(!n)return {};
    offset=std::min(offset,room-total);
    return {preferEnd?end-offset-total:start+offset,total,gap,n};
}
inline RECT trackBounds(const Bar& bar,const Track& track){
    auto r=bar.area;
    if(bar.side()){r.top=track.start;r.bottom=r.top+track.length;}
    else{r.left=track.start;r.right=r.left+track.length;}
    return r;
}

// Each vertical group keeps its own label and value together, even when
// CPU load and temperature are adjacent in the user's priority order.
inline wstring sideRate(double rate,bool bytes){
    if(!(rate>=0)||!std::isfinite(rate))return L"—";
    if(!bytes)rate*=8;
    int unit=0;
    while(rate>=999.5&&unit<4){rate/=1000;++unit;}
    return number(rate,L"",unit&&rate<9.95?1:0)+std::array{L"",L"k",L"M",L"G",L"T"}[unit]+(bytes?L"B":L"b");
}
inline std::vector<Group> sideGroups(const Config& c,const Sample& s,bool details){
    std::vector<Group> result;
    for(int id:c.order)if(c.enabled[id]){
        auto g=reading(id,c,s);
        if(id==Network){
            g.a.value=g.a.label+sideRate(s.up,c.bytes);
            g.b.value=g.b.label+sideRate(s.down,c.bytes);
            g.a.label.clear();g.b.label.clear();
        }else{
            if(id==Uptime&&s.uptime>=86400){
                auto days=s.uptime/86400;
                g.a.value=to_wstring(days)+L"d";
                if(days<10)g.a.value+=to_wstring(s.uptime/3600%24)+L"h";
            }else if(id==Uptime){
                g.a.value=to_wstring(s.uptime/3600)+L"h"+to_wstring(s.uptime/60%60)+L"m";
            }
            if(!details)g.b={};
            else if(!g.b.value.empty()){
                if(id==Battery)g.b.value=s.power==BatteryState::OnBattery?L"DC":L"AC";
                if(id==Disk)g.a.label=g.b.label;
                g.b.label.clear();
                std::erase(g.b.value,L' ');
            }
        }
        result.push_back(std::move(g));
    }
    return result;
}
inline int sideLines(const Group& item){
    return int(!item.a.label.empty())+1+int(!item.b.value.empty());
}
}
