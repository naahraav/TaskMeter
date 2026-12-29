// Keep the developer's local source paths out of distributed WinRT errors.
#define WINRT_NO_SOURCE_LOCATION
#include "layout.h"
#undef GetCurrentTime
#include <MddBootstrap.h>
#include <microsoft.ui.xaml.window.h>
#include <commctrl.h>
#pragma comment(lib, "comctl32.lib")
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <winrt/Microsoft.UI.h>
#include <winrt/Microsoft.UI.Xaml.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Controls.Primitives.h>
#include <winrt/Microsoft.UI.Xaml.XamlTypeInfo.h>
#include <winrt/Microsoft.UI.Xaml.Markup.h>
#include <winrt/Microsoft.UI.Xaml.Media.h>
#include <winrt/Microsoft.UI.Xaml.Input.h>
#include <winrt/Microsoft.UI.Xaml.Shapes.h>
#include <winrt/Microsoft.UI.Windowing.h>
#include <winrt/Microsoft.UI.Dispatching.h>
#include <winrt/Microsoft.UI.Text.h>
#include <winrt/Windows.Graphics.h>
#include <fstream>
#include <functional>

using namespace winrt;
using namespace tmeter;
namespace x=Microsoft::UI::Xaml;
namespace ui=x::Controls;
namespace media=x::Media;
namespace mark=x::Markup;
using Windows::Foundation::IInspectable;
bool smoke=false;
int firstPage=Metrics;
void logError(const wstring& msg){
    std::ofstream(folder()/L"TaskMeter-error.log",std::ios::app)<<to_string(msg)<<"\n";
    if(!smoke) MessageBoxW(nullptr,msg.c_str(),L"TaskMeter Settings",MB_ICONERROR);
}
x::FrameworkElement parse(const wstring& source){
    return mark::XamlReader::Load(source).as<x::FrameworkElement>();
}
x::FrameworkElement shell(){
    auto r=FindResourceW(nullptr,MAKEINTRESOURCE(2),RT_RCDATA);
    auto data=static_cast<const char*>(LockResource(LoadResource(nullptr,r)));
    return parse(to_hstring(std::string_view(data,SizeofResource(nullptr,r))).c_str());
}
#include "pages.h"
LRESULT CALLBACK minWindow(HWND h,UINT msg,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(msg==WM_GETMINMAXINFO){
        auto info=reinterpret_cast<MINMAXINFO*>(l);
        auto dpi=GetDpiForWindow(h);
        info->ptMinTrackSize={MulDiv(760,dpi,96),MulDiv(530,dpi,96)};
        return 0;
    }
    return DefSubclassProc(h,msg,w,l);
}
struct App : x::ApplicationT<App,mark::IXamlMetadataProvider>{
    x::XamlTypeInfo::XamlControlsXamlMetaDataProvider provider;
    x::Window window{nullptr};
    std::unique_ptr<Settings> settings;
    mark::IXamlType GetXamlType(Windows::UI::Xaml::Interop::TypeName const& name){return provider.GetXamlType(name);}
    mark::IXamlType GetXamlType(hstring const& name){return provider.GetXamlType(name);}
    auto GetXmlnsDefinitions(){return provider.GetXmlnsDefinitions();}
    void OnLaunched(x::LaunchActivatedEventArgs const&){
        try{
            Resources().MergedDictionaries().Append(ui::XamlControlsResources{});
            window=x::Window{};
            window.Title(L"TaskMeter");
            HWND hwnd{};
            check_hresult(window.as<IWindowNative>()->get_WindowHandle(&hwnd));
            auto icon=LoadIconW(GetModuleHandle(nullptr),MAKEINTRESOURCE(1));
            SendMessageW(hwnd,WM_SETICON,ICON_BIG,(LPARAM)icon);
            SendMessageW(hwnd,WM_SETICON,ICON_SMALL,(LPARAM)icon);
            window.SystemBackdrop(media::MicaBackdrop{});
            auto root=shell();
            window.ExtendsContentIntoTitleBar(true);
            window.Content(root);
            window.SetTitleBar(root.FindName(L"DragRegion").as<x::UIElement>());
            SetWindowSubclass(hwnd,minWindow,1,0);
            settings=std::make_unique<Settings>(root,hwnd,window.AppWindow().TitleBar());
            window.Activate();
            if(smoke){
                if(root.IsLoaded())settings->check(window);
                else root.Loaded([this](auto&&,auto&&){settings->check(window);});
            }
        }catch(const hresult_error& e){logError(e.message().c_str());ExitProcess(3);}
    }
};
// FindWindow alone misses the interval between starting Settings and creating
// its WinUI event window. Elect one owner before bootstrapping the runtime.
class SettingsInstance {
    winrt::handle mutex;
    bool owned=false;
public:
    bool acquire(int page){
        mutex.attach(CreateMutexW(nullptr,FALSE,L"Local\\TaskMeter.Settings.Instance.1"));
        if(!mutex)throw_last_error();
        auto deadline=GetTickCount64()+10000;
        for(;;){
            if(auto target=FindWindowW(SettingsClass,nullptr)){
                DWORD pid=0;GetWindowThreadProcessId(target,&pid);
                if(pid)AllowSetForegroundWindow(pid);
                if(PostMessageW(target,Navigate,page,0))return false;
            }
            if(owned)return true;
            // Only a secondary process waits. A normal close or a crashed
            // owner releases the mutex so a pending request can take over.
            DWORD result=WaitForSingleObject(mutex.get(),40);
            if(result==WAIT_FAILED)throw_last_error();
            owned=result==WAIT_OBJECT_0||result==WAIT_ABANDONED;
            if(!owned&&GetTickCount64()>=deadline)return false;
        }
    }
    ~SettingsInstance(){if(owned)ReleaseMutex(mutex.get());}
};
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR cmd,int){
    smoke=wcsstr(cmd,L"--smoke")!=nullptr;
    if(*cmd>=L'0' && *cmd<=L'8') firstPage=*cmd-L'0';
    SettingsInstance instance;
    if(!smoke){
        try {
            if(!instance.acquire(firstPage))return 0;
        }catch(const hresult_error& e){logError(e.message().c_str());return 1;}
        if(!FindWindowW(HostClass,nullptr)) launch(L"TaskMeter.exe",L"--background");
    }
    if(FAILED(MddBootstrapInitialize(0x00010007,nullptr,{}))){
        logError(L"Install Microsoft Windows App Runtime 1.7 (x64) to open TaskMeter Settings.");return 2;
    }
    try {
        init_apartment(apartment_type::single_threaded);
        x::Application::Start([](auto&&){make<App>();});
        uninit_apartment();
    }catch(const hresult_error& e){logError(e.message().c_str());return 1;}
    MddBootstrapShutdown();
    return 0;
}
