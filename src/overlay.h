#pragma once
#include "taskbar.h"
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
            if(SUCCEEDED(buttons->GetElement(i,&e)) && SUCCEEDED(e->get_CachedBoundingRectangle(&r))
                &&r.right>r.left&&r.bottom>result.area.top&&r.top<result.area.bottom)
                result.used.emplace_back(r.left-3,r.right+3);
        }
        result.valid=!result.used.empty();
        RECT tray{};
        if(GetWindowRect(FindWindowExW(bar,nullptr,L"TrayNotifyWnd",nullptr),&tray))
            result.used.emplace_back(tray.left-3,tray.right);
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
    void paint(HWND hwnd,const Config& c,const Sample& sample,const Bar& bar){
        auto hide=[&]{frameReady=false;ShowWindow(hwnd,SW_HIDE);};
        RECT bounds{};
        auto task=bar.window;
        hidden=0;
        if(!bar.valid||!c.shown||!IsWindowVisible(task)||!GetWindowRect(task,&bounds)||!EqualRect(&bounds,&bar.area)){
            hide();return;
        }
        int h=bounds.bottom-bounds.top;
        float scale=bar.dpi/96.f;
        int line=c.compact?h:h/2;
        if(h<20||h>200||!prepare(c,std::min(c.size*scale,line*.80f))){hide();return;}
        auto items=groups(c,sample);
        int gap=int(c.gap*scale), offset=int(c.offset*scale),pad=int(4*scale);
        std::vector<int> widths;
        int width=2*pad;
        auto lineWidth=[&](const Line& l){
            int actual=length(l.value);
            if(l.networkRate()) actual=std::max(actual,length(c.bytes?L"99.9 MB/s":L"99.9 Mbps"));
            if(l.label==L"CPU"||l.label==L"GPU")actual=std::max(actual,length(L"100°C"));
            if(l.label==L"RAM"||l.label==L"Disk")actual=std::max(actual,length(L"100%"));
            if(l.label==L"Used"||(l.label.size()==2&&l.label.back()==L':'))actual=std::max(actual,length(L"99.9 GB"));
            return length(l.label)+pad+actual;
        };
        for(auto& item:items){
            int w=std::max(lineWidth(item.a),lineWidth(item.b));
            width+=w+(widths.empty()?0:gap);widths.push_back(w);
        }
        auto [left,right]=selectGap(bar.used,bounds.left,bounds.right,width+offset,c.position==1);
        if(width>right-left&&widths.size()>1){
            int slots=int(widths.size())-1;
            int reduce=std::min(gap-int(4*scale),(width-(right-left)+slots-1)/slots);
            gap-=reduce;width-=slots*reduce;
        }
        if(width>right-left&&c.size>10&&right-left>200){
            Config smaller=c;--smaller.size;
            paint(hwnd,smaller,sample,bar);return;
        }
        // In a crowded taskbar preserve whole groups, never overlap shell buttons.
        while(!widths.empty()&&width>right-left){
            width-=widths.back()+gap;widths.pop_back();++hidden;
        }
        if(widths.empty()){hide();return;}
        offset=std::min(offset,right-left-width);
        int x=c.position?right-offset-width:left+offset;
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
            auto draw=[&](const Line& l,int top,int height){
                if(l.value.empty())return;
                unsigned val=c.autoContrast?(bright?0x15191f:0xf9fafc):accents[c.text];
                unsigned label=c.autoContrast?(bright?0x424752:0xcbd3df):val;
                text(l.label,pos,top,height,l.color(c,bright,label));
                text(l.value,pos+length(l.label)+pad,top,height,l.color(c,bright,val));
            };
            int row=std::min(line,int(std::ceil(fontSize*1.26f)));
            int dy=std::clamp(int(c.vertical*scale),row-line,line-row);
            for(size_t i=0;i<widths.size();++i){
                auto& item=items[i];
                if(i&&c.dividers){
                    brush->SetColor(D2D1::ColorF(bright?0x000000u:0xffffffu,.29f));
                    float xx=float(pos-gap/2)+.5f;
                    target->DrawLine({xx,h*.16f},{xx,h*.84f},brush.Get());
                }
                if(item.b.value.empty())draw(item.a,dy,h);
                else{draw(item.a,h/2-row+dy,row);draw(item.b,h/2+dy,row);}
                pos+=widths[i]+gap;
            }
            if(SUCCEEDED(target->EndDraw())){
                POINT dest{x,bounds.top},src{};
                if(attached)MapWindowPoints(nullptr,task,&dest,1);
                SIZE size{width,h};BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
                ok=UpdateLayeredWindow(hwnd,nullptr,&dest,&size,dc,&src,0,&blend,ULW_ALPHA);
            }else {target.Reset();brush.Reset();}
        }
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
        if(ok)frameReady=true;
        sync(hwnd,c,bar);
    }
};
}
