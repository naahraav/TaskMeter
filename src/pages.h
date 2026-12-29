#pragma once
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.System.h>
#include <winrt/Microsoft.UI.Xaml.Automation.h>
#include <winrt/Microsoft.UI.Xaml.Documents.h>
#include <deque>
#include <random>

using WStringList=std::vector<wstring>;
using Brush=media::SolidColorBrush;
using FontWeight=Windows::UI::Text::FontWeight;
using Element=x::FrameworkElement;
using Visible=x::Visibility;
using Horizontal=x::HorizontalAlignment;
using Vertical=x::VerticalAlignment;
using Inspect=Windows::Foundation::IInspectable;
inline Brush ink(unsigned rgb, BYTE opacity=255){
    return Brush(Windows::UI::Color{opacity,BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb)});
}
inline ui::TextBlock label(const wstring& caption,int size=14,int weight=400){
    ui::TextBlock t;t.Text(caption);t.FontSize(size);t.FontWeight(FontWeight{(uint16_t)weight});
    t.VerticalAlignment(Vertical::Center);return t;
}
inline ui::FontIcon glyph(wchar_t code,int size=17){
    ui::FontIcon i;i.Glyph(wstring(1,code));i.FontSize(size);i.VerticalAlignment(Vertical::Center);return i;
}
inline ui::StackPanel horizontal(int space){
    ui::StackPanel s;s.Orientation(ui::Orientation::Horizontal);s.Spacing(space);s.VerticalAlignment(Vertical::Center);return s;
}
inline void show(Element const& e,bool yes){e.Visibility(yes?Visible::Visible:Visible::Collapsed);}
inline void accessible(Element const& e,const wstring& text){x::Automation::AutomationProperties::SetName(e,text);}
inline void child(ui::Panel const& p,Element const& e,int column){
    ui::Grid::SetColumn(e,column);p.Children().Append(e);
}
inline ui::Grid columns(std::initializer_list<int> sizes){
    ui::Grid g;
    for(int size:sizes){
        ui::ColumnDefinition def;
        def.Width({double(size>0?size:1),size<0?x::GridUnitType::Star:size==0?x::GridUnitType::Auto:x::GridUnitType::Pixel});
        g.ColumnDefinitions().Append(def);
    }
    return g;
}
const wchar_t* titles[]={L"Home",L"Metrics",L"Layout",L"Typography",L"Appearance",L"Sensors",L"Notifications",L"System",L"About"};
const wchar_t* keywords[]={L"dashboard overview charts statistics",L"network speed cpu gpu temperature usage memory disk battery uptime vram units drive",L"adaptive vertical horizontal left right top bottom position offset gap spacing divider taskbar compact lines lock click through pass clicks through display",L"font size weight text",L"theme smart colors thresholds background contrast transparent dark light",L"cpu gpu nvidia provider temperature",L"alerts limits warning",L"start refresh interval windows tray click action quick view dashboard",L"version license"};
constexpr wchar_t icons[]={0xE80F,0xE9D9,0xE8A1,0xE8D2,0xE790,0xE950,0xEA8F,0xE7F4,0xE946};
constexpr unsigned navColors[]={0xff965d,0x38cddb,0x549aff,0xad94ff,0xf494ad,0xb592ff,0xffc458,0x54a9ff,0x5fc7ff};
constexpr wchar_t metricIcons[]={0xe701,0xe950,0xe7f4,0xe964,0xeda2,0xebaa,0xe9d9,0xe7f8,0xe964,0xe823};
#include "metric_list.h"
struct Settings {
    Element root;
    Microsoft::UI::Windowing::AppWindowTitleBar caption{nullptr};
    HWND hwnd{},events{};
    Config c=Config::read();
    MetricList metricList{c,[this]{save();}};
    Sample s;
    Channel data;
    ui::ListView nav{nullptr};
    ui::StackPanel rows{nullptr};
    ui::TextBox search{nullptr};
    x::DispatcherTimer timer;
    int page=-1,previewChoice=0;
    size_t selectedRule=0;
    bool updatingLimits=false;
    Edge lastEdge=Edge::Bottom;
    Edge previewEdge() const {
        return page==Layout&&previewChoice?static_cast<Edge>(previewChoice-1):currentEdge(c.display);
    }
    bool sidePreview() const {return lastEdge==Edge::Left||lastEdge==Edge::Right;}
    ULONGLONG requestedAt=0;
    DWORD sensorError=0;
    bool navigating=false;
    std::vector<int> pages;
    std::vector<std::function<void()>> updates;
    std::deque<Sample> history;
    template<class T> T find(const wchar_t* name){return root.FindName(name).as<T>();}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Settings*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(self){
            if(m==Navigate&&w<PageCount){
                if(self->page!=int(w)||!self->search.Text().empty()){
                    self->search.Text(L"");self->go(int(w));
                }
                if(IsIconic(self->hwnd))ShowWindow(self->hwnd,SW_RESTORE);
                SetForegroundWindow(self->hwnd);return 0;
            }
            if(m==SampleReady){
                if(self->page>=0&&!self->navigating&&self->read())self->update();
                return 0;
            }
            if(m==Reload){
                self->c=Config::read();self->go(self->page);return 0;
            }
            if(m==WM_CLOSE){PostMessageW(self->hwnd,WM_CLOSE,0,0);return 0;}
        }
        return DefWindowProcW(h,m,w,l);
    }
    Settings(Element r,HWND window,Microsoft::UI::Windowing::AppWindowTitleBar bar):root(r),caption(bar),hwnd(window){
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        float scale=GetDpiForWindow(hwnd)/96.f;
        int w=std::min(int(work.right-work.left-12),int(1080*scale));
        int h=std::min(int(work.bottom-work.top-12),int(755*scale));
        SetWindowPos(hwnd,nullptr,(work.left+work.right-w)/2,(work.top+work.bottom-h)/2,w,h,SWP_NOZORDER);
        nav=find<ui::ListView>(L"Navigation");rows=find<ui::StackPanel>(L"Rows");
        search=find<ui::TextBox>(L"Search");
        auto edges=find<ui::ComboBox>(L"PreviewEdge");
        for(auto name:{L"Follow Windows",L"Bottom",L"Top",L"Left",L"Right"})
            edges.Items().Append(box_value(hstring(name)));
        edges.SelectedIndex(0);
        edges.SelectionChanged([this](Inspect const& sender,auto&&){
            int i=sender.as<ui::ComboBox>().SelectedIndex();
            if(i<0||i>4)return;
            previewChoice=i;
            if(!navigating&&page==Layout)update();
        });
        mountain();
        fillNav(L"");
        nav.SelectionChanged([this](auto&&,auto&&){
            int idx=nav.SelectedIndex();
            if(!navigating&&idx>=0&&idx<(int)pages.size()&&page!=pages[idx])go(pages[idx]);
        });
        search.TextChanged([this](auto&&,auto&&){
            auto q=search.Text();
            show(find<Element>(L"SearchIcon"),q.empty());
            fillNav(q.c_str());
        });
        search.KeyDown([this](auto&&,x::Input::KeyRoutedEventArgs const& e){
            if(e.Key()==Windows::System::VirtualKey::Enter&&!pages.empty())go(pages.front());
        });
        find<ui::HyperlinkButton>(L"LayoutLink").Click([this](auto&&,auto&&){search.Text(L"");go(Layout);});
        root.SizeChanged([this](auto&&,x::SizeChangedEventArgs const& e){
            auto width=e.NewSize().Width;
            root.as<ui::Grid>().ColumnDefinitions().GetAt(0).Width({width<850?176.:235.,x::GridUnitType::Pixel});
            show(find<Element>(L"StartGroup"),width>850);
        });
        root.ActualThemeChanged([this](auto&&,auto&&){titleColors();});
        read();go(firstPage);
        // Publish the navigation endpoint only after all page controls exist.
        if(!smoke){
            WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=SettingsClass;cls.lpfnWndProc=proc;
            if(!RegisterClassW(&cls))throw_last_error();
            events=CreateWindowExW(WS_EX_TOOLWINDOW,SettingsClass,L"",WS_POPUP,0,0,0,0,nullptr,nullptr,cls.hInstance,nullptr);
            if(!events)throw_last_error();
            SetWindowLongPtrW(events,GWLP_USERDATA,(LONG_PTR)this);
        }
        timer.Interval(std::chrono::milliseconds(1000));
        // Recover from a missed notification and keep sensor access timeouts current.
        timer.Tick([this](auto&&,auto&&){
            if(read()||page==Sensors||(page>=Metrics&&page<=Appearance&&previewEdge()!=lastEdge))update();
        });
        timer.Start();
        root.KeyDown([this](auto&&,x::Input::KeyRoutedEventArgs const& e){
            if(metricList.pointer&&e.Key()==Windows::System::VirtualKey::Escape){
                metricList.finish(false);e.Handled(true);
            }
        });
        root.Unloaded([this](auto&&,auto&&){metricList.clear();timer.Stop();if(events)DestroyWindow(events);events=nullptr;});
    }
    void check(x::Window w){
        auto queue=w.DispatcherQueue();
        queue.TryEnqueue([this,w]{
            try {
                for(int p=0;p<PageCount;++p)go(p);
                go(Appearance);
                auto saved=c;
                c.smartColors=true;
                for(size_t i=0;i<std::size(rules);++i){
                    selectedRule=i;update();root.UpdateLayout();
                    if(c.colorLimits!=saved.colorLimits)throw hresult_error(E_FAIL,L"Changed smart color limits");
                }
                c=saved;selectedRule=0;
                go(Layout);
                auto edges=find<ui::ComboBox>(L"PreviewEdge");
                for(int i:{1,3,2,4,0}){
                    edges.SelectedIndex(i);
                    root.UpdateLayout();
                    auto expected=i?static_cast<Edge>(i-1):currentEdge(c.display);
                    bool side=expected==Edge::Left||expected==Edge::Right;
                    auto strip=find<Element>(L"SidePreview"),wide=find<Element>(L"HorizontalPreview");
                    if(lastEdge!=expected||(strip.Visibility()==Visible::Visible)!=side||
                       (wide.Visibility()==Visible::Visible)==side||
                       (side&&(ui::Grid::GetColumn(strip)!=(expected==Edge::Right?2:0)||strip.ActualHeight()<=0))||
                       (!side&&ui::Grid::GetRow(find<Element>(L"PreviewBar"))!=(expected==Edge::Top?0:1)))
                        throw hresult_error(E_FAIL,L"Invalid taskbar preview "+to_wstring(i));
                }
                go(Metrics);
                const auto original=c.order;
                auto verify=[this]{
                    root.UpdateLayout();
                    if(metricList.grid.Children().Size()!=Count)throw hresult_error(E_FAIL,L"Missing metric");
                    for(int i=0;i<Count;++i){
                        auto& card=metricList.cards[c.order[i]];
                        if(ui::Grid::GetRow(card.box)!=i||card.box.Visibility()!=Visible::Visible||
                           card.box.ActualHeight()<=0||card.up.IsEnabled()!=(i>0)||card.down.IsEnabled()!=(i+1<Count))
                            throw hresult_error(E_FAIL,L"Invalid metric "+wstring(names[c.order[i]])+
                                L" index "+to_wstring(i)+L" row "+to_wstring(ui::Grid::GetRow(card.box))+
                                L" height "+to_wstring(card.box.ActualHeight())+L" up "+to_wstring(card.up.IsEnabled())+
                                L" down "+to_wstring(card.down.IsEnabled()));
                    }
                };
                verify();
                for(int id:{Disk,Battery,Network}){
                    int old=metricList.index(id);
                    metricList.move(old,0);verify();
                    metricList.move(0,Count-1);verify();
                    metricList.move(Count-1,old);verify();
                }
                if(c.order!=original)throw hresult_error(E_FAIL,L"Metric order changed");
                w.Close();
            }catch(hresult_error const& e){logError(L"Page "+to_wstring(page)+L": "+e.message().c_str());ExitProcess(4);}
        });
    }
    void mountain(){
        auto canvas=find<ui::Canvas>(L"Peaks");
        std::mt19937 gen(481);
        unsigned colors[]={0x445987,0x2e4979,0x203967,0x172e54,0x101f39};
        for(int j=0;j<5;j++){
            x::Shapes::Polygon poly;media::PointCollection pts;
            pts.Append({0,80});
            float current=0;
            for(int i=0;i<=800;i+=2){
                current=.91f*current+((int(gen()%100)-50)/34.f);
                float y=40.f+j*8.f+7.f*std::sin(i*.023f+j*1.1f)+current;
                y-=(24-j*4)*std::max(0.f,1.f-std::abs(i-310.f)/120.f);
                pts.Append({float(i),y});
            }
            pts.Append({800,80});poly.Points(pts);poly.Fill(ink(colors[j]));canvas.Children().Append(poly);
        }
    }
    void fillNav(wstring q){
        navigating=true;
        std::transform(q.begin(),q.end(),q.begin(),towlower);
        nav.Items().Clear();pages.clear();
        for(int i=0;i<PageCount;i++){
            wstring all=wstring(titles[i])+L" "+keywords[i];
            std::transform(all.begin(),all.end(),all.begin(),towlower);
            if(all.find(q)==wstring::npos)continue;
            pages.push_back(i);
            auto row=horizontal(14);row.Height(40);
            auto ico=glyph(icons[i],17);ico.Foreground(ink(navColors[i]));
            row.Children().Append(ico);row.Children().Append(label(titles[i]));
            nav.Items().Append(row);
            if(page==i)nav.SelectedIndex((int)pages.size()-1);
        }
        navigating=false;
    }
    bool read(){
        auto previous=s.stamp;
        bool wasPaused=s.paused;
        data.transfer(s,false);
        if(!s.paused&&s.stamp&&(history.empty()||history.back().stamp!=s.stamp)){
            history.push_back(s);if(history.size()>60)history.pop_front();
        }
        return s.stamp!=previous||s.paused!=wasPaused;
    }
    void update(){
        if(page>=Metrics&&page<=Appearance)preview();
        for(auto& f:updates)f();
    }
    void save(){
        c.validate();
        if(!smoke){
            auto status=find<ui::TextBlock>(L"Status");
            bool ok=c.save();
            if(!ok)status.Text(L"TaskMeter could not save your settings.");
            show(status,!ok);
            if(ok)if(auto host=FindWindowW(HostClass,nullptr))PostMessageW(host,Reload,0,0);
        }
        theme();update();
    }
    void theme(){
        bool bright=light(c,true);
        root.RequestedTheme(c.theme==0?x::ElementTheme::Default:bright?x::ElementTheme::Light:x::ElementTheme::Dark);
        titleColors();
    }
    void titleColors(){
        bool bright=light(c,true);
        auto color=ink(bright?0x171717:0xfefefe).Color();
        auto clear=ink(0,0).Color();
        caption.ButtonForegroundColor(color);
        caption.ButtonInactiveForegroundColor(ink(bright?0x464646:0xcacaca).Color());
        caption.ButtonHoverForegroundColor(color);
        caption.ButtonBackgroundColor(clear);
        caption.ButtonInactiveBackgroundColor(clear);
        caption.ButtonHoverBackgroundColor(ink(bright?0:0xffffff,30).Color());
    }
    void previewSide(bool bright,Brush const& base,const wchar_t* time){
        bool right=lastEdge==Edge::Right,bottom=c.sidePosition==1;
        auto strip=find<ui::Border>(L"SidePreview");
        ui::Grid::SetColumn(strip,right?2:0);
        strip.Margin({right?16.:0.,0,right?0.:16.,0});
        strip.Background(find<ui::Grid>(L"PreviewBar").Background());
        auto clock=find<ui::TextBlock>(L"SideClock");
        clock.Text(time);clock.Foreground(base);
        for(auto name:{L"SideSearch",L"SideApps"})find<ui::FontIcon>(name).Foreground(base);
        auto view=find<ui::Viewbox>(L"SideView");
        auto iconsPanel=find<ui::StackPanel>(L"SideIcons");
        auto defs=find<ui::Grid>(L"SideGrid").RowDefinitions();
        ui::Grid::SetRow(view,bottom?1:0);
        ui::Grid::SetRow(iconsPanel,bottom?0:1);
        defs.GetAt(bottom?1:0).Height({1.,x::GridUnitType::Star});
        defs.GetAt(bottom?0:1).Height({1.,x::GridUnitType::Auto});
        view.VerticalAlignment(bottom?Vertical::Bottom:Vertical::Top);
        double inset=std::min(48,c.sideOffset);
        view.Margin({0,bottom?0.:inset,0,bottom?inset:0.});
        auto p=find<ui::StackPanel>(L"SideReadings");
        p.Children().Clear();p.Spacing(c.sideDividers?(c.sideGap-1)*.5:c.sideGap);
        auto items=sideGroups(c,s,c.sideDetails);
        if(!c.shown||items.empty()){
            auto t=label(c.shown?L"No metrics":L"Hidden",11);t.Foreground(base);p.Children().Append(t);return;
        }
        unsigned val=c.autoContrast?(bright?0x15191f:0xf9fafc):accents[c.text];
        unsigned key=c.autoContrast?(bright?0x424752:0xcbd3df):val;
        for(auto& g:items){
            if(p.Children().Size()&&c.sideDividers){
                ui::Border divider;divider.Width(36);divider.Height(1);divider.Background(base);
                divider.Opacity(.29);p.Children().Append(divider);
            }
            ui::StackPanel box;
            auto add=[&](const wstring& str,unsigned color){
                if(str.empty())return;
                auto t=label(str,c.sideSize,400+c.weight*150);
                t.FontFamily(media::FontFamily(fonts[c.font]));
                t.HorizontalAlignment(Horizontal::Center);t.Foreground(ink(color));box.Children().Append(t);
            };
            for(auto l:{&g.a,&g.b}){
                add(l->label,l->color(c,bright,key));
                add(l->value,l->color(c,bright,val));
            }
            p.Children().Append(box);
        }
    }
    void preview(){
        lastEdge=previewEdge();
        static constexpr const wchar_t* edges[]={L"Bottom",L"Top",L"Left",L"Right"};
        find<ui::TextBlock>(L"PreviewTitle").Text(wstring(L"Taskbar preview · ")+edges[int(lastEdge)]);
        show(find<Element>(L"SidePreview"),sidePreview());
        show(find<Element>(L"HorizontalPreview"),!sidePreview());
        ui::Grid::SetRow(find<Element>(L"Sky"),lastEdge==Edge::Top?1:0);
        ui::Grid::SetRow(find<Element>(L"PreviewBar"),lastEdge==Edge::Top?0:1);
        bool bright=c.transparent?light(c):c.background==5;
        auto p=find<ui::StackPanel>(L"Readings");
        auto bar=find<ui::Grid>(L"PreviewBar");
        bar.Background(ink(c.transparent?(bright?0xe9eef7:0x10141c):accents[c.background]));
        auto base=ink(bright?0x13151a:0xffffff);
        for(auto box:bar.Children()){
            if(auto panel=box.try_as<ui::StackPanel>()){
                for(auto e:panel.Children()){
                    if(auto icon=e.try_as<ui::FontIcon>())icon.Foreground(base);
                }
            }
        }
        auto clock=find<ui::TextBlock>(L"Clock");clock.Foreground(base);
        SYSTEMTIME now{};GetLocalTime(&now);wchar_t time[64],date[64];
        GetTimeFormatW(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&now,nullptr,time,64);
        if(sidePreview()){previewSide(bright,base,time);return;}
        GetDateFormatW(LOCALE_USER_DEFAULT,DATE_SHORTDATE,&now,nullptr,date,64);
        clock.Text(wstring(time)+L"\n"+date);
        p.Children().Clear();p.Spacing(c.gap/2.);
        auto view=p.Parent().try_as<ui::Viewbox>();
        if(view){
            view.HorizontalAlignment(page==Layout?(c.position?Horizontal::Right:Horizontal::Left):Horizontal::Center);
            auto inset=page==Layout?std::min(80.,double(c.offset)):0.;
            view.Margin({c.position?0.:inset,0,c.position?inset:0.,0});
        }
        p.Translation({0,float(c.vertical),0});
        auto list=groups(c,s);
        if(list.empty()||!c.shown){
            auto t=label(!c.shown?L"Monitor hidden":L"No metrics selected",12);t.Foreground(base);p.Children().Append(t);return;
        }
        for(auto& g:list){
            if(p.Children().Size()&&c.dividers){
                ui::Border b;b.Width(1);b.Height(28);b.VerticalAlignment(Vertical::Center);b.Background(base);b.Opacity(.32);p.Children().Append(b);
            }
            ui::StackPanel box;box.VerticalAlignment(Vertical::Center);
            for(auto& l:{g.a,g.b}){
                if(l.value.empty()) continue;
                auto line=horizontal(5);
                auto color=c.autoContrast?(bright?0x16191fu:0xf8fafdu):accents[c.text];
                color=l.color(c,bright,color);
                for(auto& str:{l.label,l.value}){
                    auto t=label(str,c.size,400+c.weight*150);
                    t.FontFamily(media::FontFamily(fonts[c.font]));
                    t.Foreground(ink(color));if(str==l.label&&l.tone==LineTone::Normal)t.Opacity(.81);
                    line.Children().Append(t);
                }
                box.Children().Append(line);
            }
            p.Children().Append(box);
        }
    }
    void heading(const wstring& text,const wstring& tip=L""){
        auto g=columns({-1,0});
        g.Margin({0,rows.Children().Size()?14.:2.,0,5});
        child(g,label(text,15,600),0);
        auto t=label(tip,12);t.Opacity(.73);child(g,t,1);rows.Children().Append(g);
    }
    void note(const wstring& text){
        auto t=label(text,13);t.TextWrapping(x::TextWrapping::Wrap);t.Opacity(.76);t.Margin({2,6,0,8});rows.Children().Append(t);
    }
    ui::Border card(x::UIElement const& content){
        ui::Border b;b.CornerRadius({5,5,5,5});b.Child(content);
        b.Background(ink(0xffffff,light(c,true)?174:14));b.BorderBrush(ink(0,22));b.BorderThickness({1,1,1,1});return b;
    }
    void row(wchar_t symbol,const wstring& title,Element const& control,const wstring& detail=L""){
        auto g=columns({36,-1,0});g.MinHeight(detail.empty()?52:68);g.Padding({16,7,12,7});
        auto ico=glyph(symbol);ico.HorizontalAlignment(Horizontal::Left);child(g,ico,0);
        ui::StackPanel titleBox;titleBox.VerticalAlignment(Vertical::Center);titleBox.Margin({0,0,12,0});
        auto t=label(title);t.TextWrapping(x::TextWrapping::Wrap);titleBox.Children().Append(t);
        if(!detail.empty()){auto desc=label(detail,12);desc.TextWrapping(x::TextWrapping::Wrap);desc.Opacity(.72);titleBox.Children().Append(desc);}
        child(g,titleBox,1);
        control.VerticalAlignment(Vertical::Center);accessible(control,title);
        child(g,control,2);rows.Children().Append(card(g));
    }
    ui::ToggleSwitch toggle(bool& value){
        ui::ToggleSwitch t;t.IsOn(value);t.MinWidth(88);t.HorizontalAlignment(Horizontal::Right);
        t.Toggled([this,ptr=&value](Inspect const& sourceArg,auto&&){auto sender=sourceArg.as<ui::ToggleSwitch>();*ptr=sender.IsOn();save();});
        return t;
    }
    ui::ComboBox choose(int& value,const WStringList& choices){
        ui::ComboBox box;box.MinWidth(165);
        for(auto& str:choices)box.Items().Append(box_value(str));
        box.SelectedIndex(value);
        box.SelectionChanged([this,ptr=&value](Inspect const& sourceArg,auto&&){auto sender=sourceArg.as<ui::ComboBox>();
            if(sender.SelectedIndex()<0)return;
            *ptr=sender.SelectedIndex();save();
            if(ptr==&c.theme)root.DispatcherQueue().TryEnqueue([this]{go(page);});
        });
        return box;
    }
    ui::NumberBox num(int& value,int low,int high){
        ui::NumberBox box;box.Minimum(low);box.Maximum(high);box.Value(value);box.Width(131);
        box.SpinButtonPlacementMode(ui::NumberBoxSpinButtonPlacementMode::Inline);
        box.ValueChanged([this,ptr=&value](Inspect const& sourceArg,auto&&){auto sender=sourceArg.as<ui::NumberBox>();
            if(!std::isfinite(sender.Value()))return;
            *ptr=(int)std::round(sender.Value());save();
        });
        return box;
    }
    ui::Button button(const wstring& text,std::function<void()> action){
        ui::Button b;b.Content(box_value(text));b.Click([action](auto&&,auto&&){action();});return b;
    }
    void live(wchar_t symbol,const wstring& title,std::function<wstring()> fn,const wstring& detail=L""){
        auto t=label(L"",14,600);t.Margin({0,0,8,0});
        updates.push_back([t,fn]{t.Text(fn());});row(symbol,title,t,detail);
    }
    void go(int p);
    void metrics();
    void home();
    void colorSettings();
    void rest();
};
#include "views.h"
