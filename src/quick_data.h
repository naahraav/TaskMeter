#pragma once
#include "model.h"
#include <deque>

namespace tmeter {
// Keep just the two utilization series. A taskbar rescan can deliver the
// same sample twice. Paused intervals and missing data must leave gaps.
struct QuickHistory {
    struct Point {uint64_t stamp;double cpu,gpu;bool gap;};
    std::deque<Point> points;
    bool interrupted=false;
    static constexpr uint64_t duration=60000;
    void add(const Sample& s,int interval){
        if(s.paused){interrupted=true;return;}
        if(!s.stamp||(!points.empty()&&s.stamp<=points.back().stamp))return;
        while(!points.empty()&&s.stamp-points.front().stamp>duration)points.pop_front();
        bool gap=interrupted||(!points.empty()&&s.stamp-points.back().stamp>uint64_t(2*interval+500));
        points.push_back({s.stamp,s.cpu,s.gpu,gap});
        interrupted=false;
        if(points.size()>128)points.pop_front();
    }
};
inline constexpr int quickWidth=380,quickHeight=486;
inline RECT quickBounds(RECT work,POINT anchor,Edge edge,UINT dpi){
    const int w=std::max(1L,work.right-work.left),h=std::max(1L,work.bottom-work.top);
    int pad=std::min({MulDiv(10,dpi,96),w/4,h/4});
    double scale=std::min({dpi/96.,(w-2*pad)/double(quickWidth),(h-2*pad)/double(quickHeight)});
    int width=std::max(1,int(quickWidth*scale)),height=std::max(1,int(quickHeight*scale));
    int x=anchor.x-width/2,y=anchor.y-height/2;
    if(edge==Edge::Top)y=work.top+pad;
    if(edge==Edge::Bottom)y=work.bottom-pad-height;
    if(edge==Edge::Left)x=work.left+pad;
    if(edge==Edge::Right)x=work.right-pad-width;
    x=std::clamp(x,int(work.left)+pad,int(work.right)-width-pad);
    y=std::clamp(y,int(work.top)+pad,int(work.bottom)-height-pad);
    return {x,y,x+width,y+height};
}
}
