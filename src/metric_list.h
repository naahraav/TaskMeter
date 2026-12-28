#pragma once
#include "reorder.h"
#include <winrt/Microsoft.UI.Input.h>

// Use one persistent card per metric. Only its Grid.Row changes on drop.
// During a drag, translation leaves the layout and pointer capture intact.
struct MetricList {
    struct Card {
        ui::Border box{nullptr};
        ui::Button up{nullptr},down{nullptr};
    };
    Config& config;
    std::function<void()> save;
    std::array<Card,Count> cards;
    ui::Grid grid{nullptr};
    ui::ScrollViewer scroll{nullptr};
    x::DispatcherTimer edgeTimer;
    x::Input::Pointer pointer{nullptr};
    ui::Border grip{nullptr};
    media::Brush background{nullptr},outline{nullptr};
    int from=-1,to=-1;
    double start=0,y=0;

    MetricList(Config& c,std::function<void()> onChange):config(c),save(std::move(onChange)){
        edgeTimer.Interval(std::chrono::milliseconds(30));
        edgeTimer.Tick([this](auto&&,auto&&){
            if(!pointer)return;
            double speed=y<30?y-30:std::max(0.,y-scroll.ViewportHeight()+30);
            double next=std::clamp(scroll.VerticalOffset()+std::clamp(speed*.4,-16.,16.),0.,scroll.ScrollableHeight());
            if(next!=scroll.VerticalOffset())
                scroll.ChangeView(nullptr,box_value(next).as<Windows::Foundation::IReference<double>>(),nullptr,true);
            preview();
        });
    }
    void beginList(ui::ScrollViewer const& viewer){
        scroll=viewer;
        grid=ui::Grid{};
        for(int i=0;i<Count;++i){
            ui::RowDefinition row;
            row.Height({1.,x::GridUnitType::Auto});
            grid.RowDefinitions().Append(row);
        }
    }
    void clear(){
        finish(false);
        cards={};grid=nullptr;scroll=nullptr;
    }
    int index(int id)const{
        return int(std::find(config.order.begin(),config.order.end(),id)-config.order.begin());
    }
    void layout(){
        for(int i=0;i<Count;++i){
            auto& row=cards[config.order[i]];
            ui::Grid::SetRow(row.box,i);
            row.up.IsEnabled(i>0);
            row.down.IsEnabled(i+1<Count);
        }
    }
    void move(int oldIndex,int newIndex){
        if(pointer||!moveMetric(config,oldIndex,newIndex))return;
        layout();
        save();
    }
    void step(int id,int direction){
        int pos=index(id);
        move(pos,pos+direction);
    }
    void preview(){
        std::array<double,Count> heights{};
        double low=0,high=0;
        for(int i=0;i<Count;++i){
            heights[i]=grid.RowDefinitions().GetAt(i).ActualHeight();
            if(i<from)low-=heights[i];
            if(i>from)high+=heights[i];
        }
        const double delta=std::clamp(y+scroll.VerticalOffset()-start,low,high);
        to=dropIndex(heights,from,delta);
        for(int i=0;i<Count;++i){
            double shift=0;
            if(i==from)shift=delta;
            else if(i>from&&i<=to)shift=-heights[from];
            else if(i<from&&i>=to)shift=heights[from];
            cards[config.order[i]].box.Translation({0,float(shift),0});
        }
    }
    void finish(bool commit){
        if(!pointer)return;
        edgeTimer.Stop();
        auto active=std::exchange(pointer,nullptr);
        auto handle=std::exchange(grip,nullptr);
        auto box=cards[config.order[from]].box;
        ui::Canvas::SetZIndex(box,0);
        box.Background(background);box.BorderBrush(outline);
        background=nullptr;outline=nullptr;
        for(auto& card:cards)card.box.Translation({0,0,0});
        handle.ReleasePointerCapture(active);
        if(commit)move(from,to);
        from=to=-1;
    }
    void attach(int id,ui::Border const& handle){
        auto box=cards[id].box;
        grid.Children().Append(box);
        handle.ManipulationMode(x::Input::ManipulationModes::None);
        handle.PointerPressed([this,id](Inspect const& sender,x::Input::PointerRoutedEventArgs const& e){
            if(pointer||!scroll)return;
            auto point=e.GetCurrentPoint(scroll);
            if(!point.Properties().IsLeftButtonPressed())return;
            auto target=sender.as<ui::Border>();
            if(!target.CapturePointer(e.Pointer()))return;
            e.Handled(true);
            pointer=e.Pointer();grip=target;
            from=to=index(id);
            y=point.Position().Y;
            start=y+scroll.VerticalOffset();
            auto box=cards[id].box;
            background=box.Background();outline=box.BorderBrush();
            box.Background(ink(light(config,true)?0xf4f9ff:0x303848));
            box.BorderBrush(ink(light(config,true)?0x0067c0:0x60cdff));
            ui::Canvas::SetZIndex(box,1);
        });
        handle.PointerMoved([this](auto&&,x::Input::PointerRoutedEventArgs const& e){
            if(!pointer||e.Pointer().PointerId()!=pointer.PointerId())return;
            y=e.GetCurrentPoint(scroll).Position().Y;
            if(!edgeTimer.IsEnabled()&&std::abs(y+scroll.VerticalOffset()-start)>=4)edgeTimer.Start();
            preview();e.Handled(true);
        });
        handle.PointerReleased([this](auto&&,x::Input::PointerRoutedEventArgs const& e){
            if(!pointer||e.Pointer().PointerId()!=pointer.PointerId())return;
            auto pos=e.GetCurrentPoint(scroll).Position();
            y=pos.Y;preview();e.Handled(true);
            finish(pos.X>=0&&pos.X<=scroll.ActualWidth()&&y>=0&&y<=scroll.ActualHeight());
        });
        auto cancel=[this](auto&&,x::Input::PointerRoutedEventArgs const& e){
            if(pointer&&e.Pointer().PointerId()==pointer.PointerId())finish(false);
        };
        handle.PointerCanceled(cancel);
        handle.PointerCaptureLost(cancel);
    }
};
