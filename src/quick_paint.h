#pragma once
#include "quick_data.h"
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

namespace tmeter {
class QuickPaint {
    template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
    ID2D1Factory* factory;
    IDWriteFactory* fonts;
    ID2D1RenderTarget* dc;
    Ptr<ID2D1SolidColorBrush> brush;
    const Config& config;
    const Sample& sample;
    const QuickHistory& history;
    bool bright;
    unsigned fg,secondary,accent;
    void color(unsigned rgb,float alpha=1){
        brush->SetColor(D2D1::ColorF(rgb,alpha));
    }
    void rect(float x,float y,float w,float h,float radius,unsigned rgb,float alpha=1){
        if(w<=0||h<=0)return;
        color(rgb,alpha);
        radius=std::min(radius,w/2);
        dc->FillRoundedRectangle(D2D1::RoundedRect({x,y,x+w,y+h},radius,radius),brush.Get());
    }
    void card(float x,float y,float width,float height){
        auto r=D2D1::RoundedRect({x,y,x+width,y+height},9,9);
        color(0xffffff,bright?.75f:.053f);
        dc->FillRoundedRectangle(r,brush.Get());
        color(fg,.075f);
        dc->DrawRoundedRectangle(r,brush.Get(),1);
    }
    void text(const wstring& str,float x,float y,float width,float height,float size,unsigned rgb,
              int weight=400,bool right=false,bool symbol=false){
        Ptr<IDWriteTextFormat> fmt;
        if(FAILED(fonts->CreateTextFormat(symbol?L"Segoe Fluent Icons":L"Segoe UI Variable Text",nullptr,
            DWRITE_FONT_WEIGHT(weight),DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,
            size,L"en-us",&fmt)))return;
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        if(right)fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
        if(symbol)fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        color(rgb);
        dc->DrawText(str.c_str(),UINT32(str.size()),fmt.Get(),{x,y,x+width,y+height},brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    void icon(const wchar_t* str,float x,float y,unsigned rgb,float size=16){
        text(str,x,y,22,24,size,rgb,400,false,true);
    }
    void plot(bool cpu,float x,float top,float w,float h,unsigned rgb){
        auto bottom=top+h;
        for(float v:{top,top+h*.5f,bottom})rect(x,v,w,1,0,fg,.085f);
        if(history.points.empty())return;
        // Fill each continuous run separately so no fabricated readings bridge a gap.
        std::array<D2D1_POINT_2F,128> line{};
        size_t n=0;
        auto drawRun=[&](bool latest){
            if(!n)return;
            if(n>1){
                Ptr<ID2D1PathGeometry> path;
                Ptr<ID2D1GeometrySink> sink;
                if(SUCCEEDED(factory->CreatePathGeometry(&path))&&SUCCEEDED(path->Open(&sink))){
                    sink->BeginFigure({line[0].x,bottom},D2D1_FIGURE_BEGIN_FILLED);
                    sink->AddLines(line.data(),UINT(n));
                    sink->AddLine({line[n-1].x,bottom});
                    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    if(SUCCEEDED(sink->Close())){
                        color(rgb,.13f);dc->FillGeometry(path.Get(),brush.Get());
                    }
                }
                color(rgb);
                for(size_t i=1;i<n;++i)dc->DrawLine(line[i-1],line[i],brush.Get(),1.7f);
            }
            if(latest||n==1){
                float r=latest?2.6f:1.5f;
                color(rgb);dc->FillEllipse({line[n-1],r,r},brush.Get());
            }
            n=0;
        };
        auto now=history.points.back().stamp;
        for(auto& point:history.points){
            double v=cpu?point.cpu:point.gpu;
            if(point.gap||v<0)drawRun(false);
            if(v<0)continue;
            float age=float(now-point.stamp)/QuickHistory::duration;
            line[n++]={x+w*(1-age),bottom-h*float(std::clamp(v,0.,100.)/100.)};
        }
        drawRun(true);
    }
    void processor(bool cpu,float left){
        unsigned rgb=cpu?(bright?0x006f9d:0x68cdfa):(bright?0x7051b4:0xc0a2ff);
        auto temp=reading(cpu?CpuTemp:GpuTemp,config,sample).a;
        auto load=reading(cpu?Cpu:Gpu,config,sample).a;
        card(left,66,170,140);
        icon(cpu?L"\uE950":L"\uE7F4",left+10,76,rgb,15);
        text(cpu?L"CPU":L"GPU",left+38,75,48,24,14,fg,600);
        text(temp.value,left+84,75,72,24,13,temp.color(config,bright,secondary),500,true);
        text(load.value,left+13,98,146,39,29,load.color(config,bright,fg),600);
        plot(cpu,left+14,142,142,35,rgb);
        text(L"60s",left+13,181,54,18,11,secondary);
        text(L"Now",left+95,181,61,18,11,secondary,400,true);
    }
public:
    QuickPaint(ID2D1Factory* d2d,IDWriteFactory* write,ID2D1RenderTarget* target,
               const Config& c,const Sample& s,const QuickHistory& points,bool white)
        :factory(d2d),fonts(write),dc(target),config(c),sample(s),history(points),bright(white),
        fg(white?0x161b24:0xf5f7fc),secondary(white?0x535d6b:0xb6becd),accent(white?0x006eaa:0x70d5ff){}
    // The hit targets use these same device-independent coordinates.
    inline static constexpr D2D1_RECT_F buttons[]={
        {290,10,326,46},{328,10,364,46},{9,436,186,479},{194,436,371,479}
    };
    static constexpr int buttonCount=int(std::size(buttons));
    void draw(bool paused,int hover,int focused,bool glass){
        dc->Clear(D2D1::ColorF(bright?0xeef2f8u:0x1c202bu,glass?.82f:1.f));
        if(FAILED(dc->CreateSolidColorBrush(D2D1::ColorF(fg),&brush)))return;
        dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        for(int i=0;i<buttonCount;++i){
            auto b=buttons[i];
            if(hover==i)rect(b.left,b.top,b.right-b.left,b.bottom-b.top,6,fg,.075f);
            if(focused==i){
                color(accent);dc->DrawRoundedRectangle({b,6,6},brush.Get(),1.5f);
            }
        }
        // TaskMeter's three-bar mark.
        rect(20,30,4,7,1,0x13afd0);rect(27,19,4,18,1,0x26b8ff);rect(34,24,4,13,1,0x24caa9);
        text(L"TaskMeter",48,12,100,32,16,fg,600);
        unsigned status=paused||!sample.stamp?levelColor(2,bright):bright?0x0a8546:0x5cdea3;
        rect(149,25,6,6,3,status);
        text(paused?L"Paused":sample.stamp?L"Live":L"Waiting",162,12,105,32,12,secondary);
        icon(L"\uE713",297,16,fg);icon(L"\uE711",335,16,fg,14);
        processor(true,16);processor(false,194);
        card(16,216,348,70);
        auto memory=reading(Ram,config,sample).a;
        icon(L"\uE964",28,226,secondary);
        text(L"Memory",56,226,82,24,14,fg,600);
        text(memoryUsage(sample),138,226,154,24,13,secondary,400,true);
        text(memory.value,293,226,56,24,15,memory.color(config,bright,fg),600,true);
        rect(31,262,318,6,3,fg,.12f);
        rect(31,262,318*std::clamp(float(sample.memory/100.),0.f,1.f),6,3,
             memory.color(config,bright,bright?0x008477:0x53d7bd));
        card(16,296,348,129);
        auto net=reading(Network,config,sample);
        icon(L"\uE74A",28,305,net.a.color(config,bright,fg),15);
        text(net.a.value,55,305,125,24,14,fg,500);
        rect(189,308,1,18,0,fg,.12f);
        icon(L"\uE74B",204,305,net.b.color(config,bright,fg),15);
        text(net.b.value,231,305,122,24,14,fg,500);
        rect(31,338,318,1,0,fg,.085f);
        auto disk=reading(Disk,config,sample);
        icon(L"\uEDA2",28,348,secondary);
        text(L"Drive "+disk.b.label,56,348,92,24,14,fg,500);
        text(disk.b.value+(sample.drive==config.drive&&sample.capacityBytes?L" free":L""),
             150,348,199,24,14,disk.b.color(config,bright,fg),500,true);
        rect(31,381,318,1,0,fg,.085f);
        auto bat=reading(Battery,config,sample);
        icon(L"\uEBAA",28,391,secondary);
        text(L"Battery",56,391,90,24,14,fg,500);
        auto power=sample.power==BatteryState::Charging?L"Charging":sample.power==BatteryState::PluggedIn?
            L"Plugged in":sample.power==BatteryState::OnBattery?L"On battery":L"";
        text(power,144,391,145,24,13,secondary,400,true);
        text(bat.a.value,290,391,59,24,14,bat.a.color(config,bright,fg),600,true);
        icon(L"\uE80F",27,445,accent);
        text(L"Open dashboard",56,445,127,24,14,accent,600);
        rect(189,447,1,21,0,fg,.15f);
        icon(L"\uE9D2",220,445,accent);
        text(L"Task Manager",249,445,117,24,14,accent,600);
    }
};
}
