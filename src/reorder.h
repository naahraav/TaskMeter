#pragma once
#include "model.h"

namespace tmeter {
// The dragged row crosses a neighbour when it has moved half that
// neighbour's height. Expanded rows can be taller than the other rows.
inline int dropIndex(const std::array<double,Count>& heights,int from,double delta){
    int to=from;
    const int step=delta<0?-1:1;
    double remaining=std::abs(delta);
    while(to+step>=0&&to+step<Count){
        const double height=heights[to+step];
        if(height<=0||remaining<height/2)break;
        remaining-=height;
        to+=step;
    }
    return to;
}
inline bool moveMetric(Config& config,int from,int to){
    if(from<0||to<0||from>=Count||to>=Count||from==to)return false;
    auto first=config.order.begin();
    if(from<to)std::rotate(first+from,first+from+1,first+to+1);
    else std::rotate(first+to,first+from,first+from+1);
    return true;
}
}
