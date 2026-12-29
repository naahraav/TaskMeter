#pragma once
#include "layout.h"
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <UIAutomation.h>
#include <dwmapi.h>

namespace tmeter {
using Microsoft::WRL::ComPtr;
class Placement {
    ComPtr<IUIAutomation> automation;
public:
    Bar scan(int display=0){
        Bar result;
        HWND bar=result.window=taskbarFor(display);
        if(!bar || !GetWindowRect(bar,&result.area)) return result;
        result.dpi=GetDpiForWindow(bar);
        if(!result.dpi||IsRectEmpty(&result.area))return result;
        int margin=MulDiv(3,result.dpi,96);
        if(!automation) CoCreateInstance(CLSID_CUIAutomation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&automation));
        ComPtr<IUIAutomationElement> root;
        ComPtr<IUIAutomationCondition> condition;
        ComPtr<IUIAutomationElementArray> buttons;
        ComPtr<IUIAutomationCacheRequest> cache;
        VARIANT type{};type.vt=VT_I4; type.lVal=UIA_ButtonControlTypeId;
        if(!automation || FAILED(automation->ElementFromHandle(bar,&root)) ||
           FAILED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId,type,&condition)) ||
           FAILED(automation->CreateCacheRequest(&cache)) ||
           FAILED(cache->AddProperty(UIA_BoundingRectanglePropertyId)) ||
           FAILED(root->FindAllBuildCache(TreeScope_Descendants,condition.Get(),cache.Get(),&buttons))) return result;
        int n=0;buttons->get_Length(&n);
        for(int i=0;i<n;++i){
            ComPtr<IUIAutomationElement> e; RECT r{};
            if(SUCCEEDED(buttons->GetElement(i,&e))&&SUCCEEDED(e->get_CachedBoundingRectangle(&r)))
                result.reserve(r,margin);
        }
        result.valid=!result.used.empty();
        RECT tray{};
        if(GetWindowRect(FindWindowExW(bar,nullptr,L"TrayNotifyWnd",nullptr),&tray))
            result.reserve(tray,margin);
        RECT after{};
        if(!GetWindowRect(bar,&after)||!EqualRect(&result.area,&after)) result.valid=false;
        return result;
    }
};
// Only our own window receives a bitmap. Explorer's drawing surface is untouched.
class Overlay {
    ComPtr<ID2D1Factory> d2d;
    ComPtr<IDWriteFactory> dw;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<IDWriteTextFormat> format;
    ComPtr<ID2D1SolidColorBrush> brush;
    int font=-1,weight=0;
    float fontSize=0;
    bool frameReady=false;
    bool prepare(const Config& c,float size){
        if(!dw) DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(dw.GetAddressOf()));
        if(!d2d) D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,d2d.GetAddressOf());
        if(!dw||!d2d) return false;
        if(!target){
            auto p=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
            if(FAILED(d2d->CreateDCRenderTarget(&p,&target))) return false;
            target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            if(FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0u),&brush))){target.Reset();return false;}
        }
        if(!format||font!=c.font||weight!=c.weight||size!=fontSize){
            font=c.font;weight=c.weight;fontSize=size;
            auto bold=weight==2?DWRITE_FONT_WEIGHT_BOLD:weight==1?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL;
            if(FAILED(dw->CreateTextFormat(fonts[font],nullptr,bold,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,size,L"en-us",&format)))return false;
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        }
        return true;
    }
    int length(const wstring& s){
        ComPtr<IDWriteTextLayout> layout;
        if(FAILED(dw->CreateTextLayout(s.c_str(),UINT32(s.size()),format.Get(),2000,200,&layout)))return 0;
        DWRITE_TEXT_METRICS m{};layout->GetMetrics(&m);
        return int(std::ceil(m.widthIncludingTrailingWhitespace));
    }
    void text(const wstring& s,int left,int top,int height,unsigned color){
        brush->SetColor(D2D1::ColorF(color));
        target->DrawText(s.c_str(),UINT32(s.size()),format.Get(),
            D2D1::RectF(float(left),float(top),float(left+1800),float(top+height)),brush.Get());
    }
public:
    int hidden=0;
    bool attached=false;
    void reset(bool child){
        attached=child;frameReady=false;hidden=0;
    }
    void sync(HWND hwnd,const Config& c,const Bar& bar){
        if(!hwnd)return;
        RECT bounds{};
        bool visible=IsWindowVisible(hwnd);
        if(!frameReady||!c.shown||!bar.valid||!IsWindowVisible(bar.window)||
           !GetWindowRect(bar.window,&bounds)||!EqualRect(&bounds,&bar.area)||
           (!attached&&fullscreenOverBar(bar.window,bounds))){
            if(visible)ShowWindow(hwnd,SW_HIDE);
            return;
        }
        bool raise=attached?GetWindow(hwnd,GW_HWNDPREV)!=nullptr:needsRaise(hwnd,bar.window);
        if(!visible||raise){
            SetWindowPos(hwnd,attached?HWND_TOP:HWND_TOPMOST,0,0,0,0,
                SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
        }
    }
    struct Frame {
        std::vector<Group> items;
        std::vector<int> spans;
        Track track;
        RECT bounds{};
        int row=0,pad=0;
    };
    Frame measure(const Config& c,const Sample& sample,const Bar& bar){
        Frame f;
        const bool side=bar.side();
        int thickness=bar.thickness();
        const float scale=bar.dpi/96.f;
        if(!bar.valid||!c.shown||!bar.dpi||thickness<16||bar.end()<=bar.start())return f;
        f.pad=int(4*scale);
        int size=side?c.sideSize:c.size;
        bool details=side&&c.sideDetails;
        f.items=side?sideGroups(c,sample,details):groups(c,sample);
        if(f.items.empty())return f;
        const int line=c.compact?thickness:thickness/2;
        for(;;){
            float pixels=side?size*scale:std::min(size*scale,line*.80f);
            if(!prepare(c,pixels))return {};
            f.row=int(std::ceil(fontSize*1.26f));
            if(!side)f.row=std::min(f.row,line);
            f.spans.clear();
            auto lineWidth=[&](const Line& l){
                if(l.value.empty())return 0;
                int actual=length(l.value);
                if(l.networkRate())actual=std::max(actual,length(c.bytes?L"99.9 MB/s":L"99.9 Mbps"));
                if(l.label==L"CPU"||l.label==L"GPU")actual=std::max(actual,length(L"100°C"));
                if(l.label==L"RAM"||l.label==L"Disk"||l.label==L"BAT")actual=std::max(actual,length(L"100%"));
                if(l.label==L"Used"||(l.label.size()==2&&l.label.back()==L':'))actual=std::max(actual,length(L"99.9 GB"));
                return length(l.label)+f.pad+actual;
            };
            for(const auto& item:f.items){
                f.spans.push_back(side?sideLines(item)*f.row:std::max(lineWidth(item.a),lineWidth(item.b)));
            }
            int gap=int((side?c.sideGap:c.gap)*scale);
            int offset=int((side?c.sideOffset:c.offset)*scale);
            bool preferEnd=side?c.sidePosition==1:c.position==1;
            f.track=fitTrack(bar,f.spans,f.pad,gap,int(4*scale),offset,preferEnd);
            if(f.track.count==f.items.size())break;
            if(details){
                details=false;
                f.items=sideGroups(c,sample,false);
                continue;
            }
            if(size<=(side?9:10))break;
            --size;
        }
        if(f.track.count)f.bounds=trackBounds(bar,f.track);
        return f;
    }
    void paint(HWND hwnd,const Config& c,const Sample& sample,const Bar& bar){
        auto hide=[&]{frameReady=false;ShowWindow(hwnd,SW_HIDE);};
        RECT bounds{};
        auto task=bar.window;
        hidden=0;
        if(!bar.valid||!c.shown||!IsWindowVisible(task)||!GetWindowRect(task,&bounds)||!EqualRect(&bounds,&bar.area)){
            hide();return;
        }
        auto frame=measure(c,sample,bar);
        hidden=int(frame.items.size()-frame.track.count);
        if(!frame.track.count){hide();return;}
        const bool side=bar.side();
        const int width=frame.bounds.right-frame.bounds.left,h=frame.bounds.bottom-frame.bounds.top;
        const int gap=frame.track.gap,pad=frame.pad,row=frame.row;
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-h,1,32,BI_RGB};
        void* bits=nullptr;
        HDC dc=CreateCompatibleDC(nullptr);
        auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!bitmap){DeleteDC(dc);hide();return;}
        auto old=SelectObject(dc,bitmap);
        RECT area{0,0,width,h};
        bool bright=c.transparent?light(c):c.background==5;
        bool ok=false;
        if(SUCCEEDED(target->BindDC(dc,&area))){
            target->BeginDraw();
            target->Clear(c.transparent?D2D1::ColorF(0u,c.locked?0.f:0.004f):D2D1::ColorF(accents[c.background]));
            int pos=pad;
            unsigned val=c.autoContrast?(bright?0x15191f:0xf9fafc):accents[c.text];
            unsigned label=c.autoContrast?(bright?0x424752:0xcbd3df):val;
            auto draw=[&](const Line& l,int top,int height){
                if(l.value.empty())return;
                text(l.label,pos,top,height,l.color(c,bright,label));
                text(l.value,pos+length(l.label)+pad,top,height,l.color(c,bright,val));
            };
            auto centered=[&](const wstring& str,int top,unsigned color){
                const int extent=length(str);
                if(extent<=0)return;
                // Long values get their own fit without moving neighbouring metrics.
                float factor=std::min(1.f,(width-2.f)/extent);
                target->SetTransform(D2D1::Matrix3x2F::Scale(factor,factor)*
                    D2D1::Matrix3x2F::Translation((width-factor*extent)/2.f,top+row*(1-factor)/2.f));
                text(str,0,0,row,color);
                target->SetTransform(D2D1::Matrix3x2F::Identity());
            };
            int line=c.compact?h:h/2;
            int dy=side?0:std::clamp(MulDiv(c.vertical,bar.dpi,96),row-line,line-row);
            for(size_t i=0;i<frame.track.count;++i){
                const auto& item=frame.items[i];
                if(i&&(side?c.sideDividers:c.dividers)){
                    brush->SetColor(D2D1::ColorF(bright?0x000000u:0xffffffu,.29f));
                    float mid=float(pos-gap/2)+.5f;
                    if(side)target->DrawLine({width*.16f,mid},{width*.84f,mid},brush.Get());
                    else target->DrawLine({mid,h*.16f},{mid,h*.84f},brush.Get());
                }
                if(side){
                    int y=pos;
                    for(const Line* l:{&item.a,&item.b}){
                        if(!l->label.empty()){centered(l->label,y,l->color(c,bright,label));y+=row;}
                        if(!l->value.empty()){centered(l->value,y,l->color(c,bright,val));y+=row;}
                    }
                }else if(item.b.value.empty())draw(item.a,dy,h);
                else{draw(item.a,h/2-row+dy,row);draw(item.b,h/2+dy,row);}
                pos+=frame.spans[i]+gap;
            }
            if(SUCCEEDED(target->EndDraw())){
                POINT dest{frame.bounds.left,frame.bounds.top},src{};
                if(attached)MapWindowPoints(nullptr,task,&dest,1);
                SIZE size{width,h};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
                ok=UpdateLayeredWindow(hwnd,nullptr,&dest,&size,dc,&src,0,&blend,ULW_ALPHA);
            }else {target.Reset();brush.Reset();}
        }
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        frameReady=ok;
        sync(hwnd,c,bar);
    }
};
}
