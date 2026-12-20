// SPDX-License-Identifier: GPL-3.0-only
// SmartTaskbar 3, 2026-12-20. Derived in part from Adaptive Tray Contrast 0.3.16,
// StillDialing, https://github.com/ramensoftware/windhawk-mods/blob/main/mods/adaptive-tray-contrast.wh.cpp
// Replaced mod entry points and private host lookup with the Windows XAML
// diagnostics service. Added reversible transparency and standalone lifecycle.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <unknwn.h>
#include <ocidl.h>
#include <xamlom.h>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <vector>
#include <utility>
#include <string_view>
#include <memory>

#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Documents.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.Storage.Streams.h>

#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
namespace {

using namespace winrt::Windows::UI::Xaml;
using winrt::Windows::UI::Color;
using winrt::Windows::UI::Colors;
using winrt::Windows::Foundation::IInspectable;

constexpr CLSID kClass={0xdd062c21,0xb476,0x4fb6,{0x94,0x7f,0x73,0xa2,0xf5,0x45,0x85,0x13}};
constexpr wchar_t kSamplerClass[]=L"SmartTaskbar.XAML.Tray.3";
constexpr wchar_t kLife[]=L"Local\\SmartTaskbar.Tray.3.Alive";
constexpr wchar_t kEnabled[]=L"Local\\SmartTaskbar.Tray.3.Enabled";
constexpr wchar_t kGlass[]=L"Local\\SmartTaskbar.Tray.3.Clear";
std::atomic<bool> g_unloading, g_session;
std::atomic<HWND> g_samplerWindow;
std::mutex g_samplerLifecycle;
HMODULE g_module;
UINT g_interval=180;
std::atomic<UINT> g_activePollMs{180};
constexpr UINT_PTR kSampleTimer=1;
bool ActiveEvent(PCWSTR name) {
    HANDLE event=OpenEventW(SYNCHRONIZE,FALSE,name);
    if(!event) return false;
    bool active=WaitForSingleObject(event,0)==WAIT_OBJECT_0;
    CloseHandle(event);
    return active;
}
struct Island {
    HWND hwnd;
    winrt::weak_ref<Hosting::DesktopWindowXamlSource> source;
    winrt::weak_ref<FrameworkElement> frame;
};
auto& Islands(){static std::vector<Island> data; return data;}
XamlRoot ReadRoot(HWND hwnd) {
    for (auto& item:Islands()) if(item.hwnd==hwnd) {
        if(auto source=item.source.get()) if(auto content=source.Content()) return content.XamlRoot();
        if(auto e=item.frame.get()) return e.XamlRoot();
    }
    return nullptr;
}
bool IsBar(HWND h) {
    wchar_t name[64]{};
    GetClassNameW(h,name,64);
    return !wcscmp(name,L"Shell_TrayWnd") || !wcscmp(name,L"Shell_SecondaryTrayWnd");
}
struct Backdrop {
    winrt::weak_ref<FrameworkElement> node;
    IInspectable original{nullptr};
    void Restore(){
        try {
            if(auto e=node.get();e && e.Opacity()==0) {
                if(original==DependencyProperty::UnsetValue()) e.ClearValue(UIElement::OpacityProperty());
                else if(original) e.SetValue(UIElement::OpacityProperty(),original);
            }
        } catch(...) {}
    }
};
void ClearSurface(DependencyObject const& obj,std::vector<Backdrop>& saved,int depth=0) {
    if(!obj || depth>14)return;
    if(auto e=obj.try_as<FrameworkElement>()) {
        auto name=e.Name();
        if((name==L"BackgroundFill" || name==L"BackgroundStroke") && e.try_as<Shapes::Rectangle>()) {
            auto local=e.ReadLocalValue(UIElement::OpacityProperty());
            if(e.Opacity()!=0 && (local==DependencyProperty::UnsetValue() ||
                local.try_as<winrt::Windows::Foundation::IPropertyValue>())) {
                saved.push_back({winrt::make_weak(e),local});
                e.Opacity(0);
            }
            return;
        }
        if(winrt::get_class_name(e)==L"SystemTray.SystemTrayFrame")return;
    }
    int n=Media::VisualTreeHelper::GetChildrenCount(obj);
    for(int i=0;i<n;++i)ClearSurface(Media::VisualTreeHelper::GetChild(obj,i),saved,depth+1);
}
#include "Contrast.inl"

Island& FindIsland(HWND hwnd) {
    for (auto& item:Islands()) if(item.hwnd==hwnd)return item;
    return Islands().emplace_back(Island{hwnd});
}
// XAML diagnostics delivers these notifications on the owner of the visual.
// The app never forwards a XAML reference to the pixel sampler thread.
void Notice(IInspectable const& obj) {
    if(auto native=obj.try_as<IDesktopWindowXamlSourceNative>()) {
        HWND bridge=nullptr;
        if(SUCCEEDED(native->get_WindowHandle(&bridge))) {
            HWND bar=GetAncestor(bridge,GA_ROOT);
            if(IsBar(bar)) {
                if(auto src=obj.try_as<Hosting::DesktopWindowXamlSource>())
                    FindIsland(bar).source=winrt::make_weak(src);
            }
        }
    } else if(auto e=obj.try_as<FrameworkElement>()) {
        auto root=e.XamlRoot();
        if(!root)return;
        for(auto& i:Islands()) if(auto src=i.source.get())
            if(auto c=src.Content(); c && c.XamlRoot()==root) return;
        auto width=static_cast<LONG>(std::round(root.Size().Width*root.RasterizationScale()));
        HWND matched=nullptr;
        for(auto cls:{L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd"}) {
            HWND h=nullptr;
            while((h=FindWindowExW(nullptr,h,cls,nullptr))) {
                RECT r{};
                if(GetWindowThreadProcessId(h,nullptr)==GetCurrentThreadId() && GetWindowRect(h,&r) &&
                   std::abs(r.right-r.left-width)<=3) {
                    if(matched)return; // Don't guess with identical monitors.
                    matched=h;
                }
            }
        }
        if(matched) FindIsland(matched).frame=winrt::make_weak(e);
    }
}

struct Observer : winrt::implements<Observer,IVisualTreeServiceCallback2> {
    winrt::com_ptr<IXamlDiagnostics> api;
    DWORD trayThread=GetWindowThreadProcessId(FindWindowW(L"Shell_TrayWnd",nullptr),nullptr);
    explicit Observer(winrt::com_ptr<IXamlDiagnostics> const& service):api(service){}
    HRESULT STDMETHODCALLTYPE OnVisualTreeChange(ParentChildRelation, VisualElement v, VisualMutationType action) noexcept override {
        if (action!=VisualMutationType::Add || !v.Type || g_unloading || GetCurrentThreadId()!=trayThread) return S_OK;
        try {
            if(wcscmp(v.Type,L"Windows.UI.Xaml.Hosting.DesktopWindowXamlSource") &&
               wcscmp(v.Type,L"SystemTray.SystemTrayFrame") && wcscmp(v.Type,L"Taskbar.TaskbarFrame") &&
               (!v.Name || wcscmp(v.Name,L"TimeInnerTextBlock")))return S_OK;
            StartOnTaskbarThread();
            winrt::com_ptr<::IInspectable> value;
            if(SUCCEEDED(api->GetIInspectableFromHandle(v.Handle,value.put())) && value)
                Notice(value.as<IInspectable>());
        }catch(...) {}
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnElementStateChanged(InstanceHandle,VisualElementState,LPCWSTR) noexcept override {return S_OK;}
};
void Session(winrt::com_ptr<IXamlDiagnostics> const& api) {
    WNDCLASSW wc{};
    wc.lpfnWndProc=SamplerProc;
    wc.lpszClassName=kSamplerClass;
    wc.hInstance=g_module;
    if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    g_unloading=false;
    g_busy=false;
    g_queue.clear();g_completed.clear();
    samples=blackChanges=whiteChanges=darkIcons=lightIcons=maxPixels=0;
    g_quit=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    g_request=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(g_quit && g_request) g_worker=CreateThread(nullptr,0,Worker,nullptr,0,nullptr);
    if(g_worker) {
        try {
            auto service=api.as<IVisualTreeService>();
            auto obs=winrt::make_self<Observer>(api);
            HRESULT code=service->AdviseVisualTreeChange(obs.get());
            // Windows may return E_UNEXPECTED after delivering the existing
            // islands. They remain usable even without future tree callbacks.
            if(SUCCEEDED(code) || g_samplerWindow.load()) {
                while(ActiveEvent(kLife) && !g_unloading) Sleep(200);
                g_unloading=true;
                service->UnadviseVisualTreeChange(obs.get());
            }
        }catch(...) {}
        g_unloading=true;
        SetEvent(g_quit);
        WaitForSingleObject(g_worker,INFINITE);
        CloseHandle(g_worker);
        g_worker=nullptr;
    }
    if (auto window=g_samplerWindow.load()) SendMessageW(window,WM_CLOSE,0,0);
    if(g_request)CloseHandle(g_request);
    if(g_quit)CloseHandle(g_quit);
    UnregisterClassW(kSamplerClass,g_module);
}
struct Site : winrt::implements<Site,IObjectWithSite> {
    winrt::com_ptr<IXamlDiagnostics> api;
    HRESULT STDMETHODCALLTYPE GetSite(REFIID riid,void** ppv) noexcept override {
        return api ? api->QueryInterface(riid,ppv) : E_FAIL;
    }
    static DWORD WINAPI Run(void* arg) {
        auto self=static_cast<Site*>(arg);
        HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        try { Session(self->api); } catch(...) {}
        self->Release();
        g_session=false;
        if(SUCCEEDED(com))CoUninitialize();
        FreeLibraryAndExitThread(g_module,0);
        return 0;
    }
    HRESULT STDMETHODCALLTYPE SetSite(IUnknown* site) noexcept override {
        if(!site){return S_OK;}
        try {
            DWORD pid=0;
            GetWindowThreadProcessId(FindWindowW(L"Shell_TrayWnd",nullptr),&pid);
            if(!ActiveEvent(kLife) || pid!=GetCurrentProcessId())return E_ACCESSDENIED;
            winrt::com_ptr<IXamlDiagnostics> diag;
            HRESULT result=site->QueryInterface(IID_PPV_ARGS(diag.put()));
            if(FAILED(result))return result;
            if(g_session.exchange(true))return S_OK;
            api=std::move(diag);
            if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,kSamplerClass,&g_module)){
                g_session=false;return E_FAIL;
            }
            AddRef();
            auto thread=CreateThread(nullptr,0,Run,this,0,nullptr);
            if(!thread){Release();FreeLibrary(g_module);g_session=false;return E_FAIL;}
            CloseHandle(thread);
            return S_OK;
        }catch(...){return winrt::to_hresult();}
    }
};
struct Factory:winrt::implements<Factory,IClassFactory> {
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID riid,void** object) noexcept override {
        if(outer)return CLASS_E_NOAGGREGATION;
        try {return winrt::make_self<Site>()->QueryInterface(riid,object);}
        catch(...){return winrt::to_hresult();}
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) noexcept override {return S_OK;}
};
}
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID cls,REFIID id,void** result) {
    if(cls!=kClass)return CLASS_E_CLASSNOTAVAILABLE;
    try{return winrt::make_self<Factory>()->QueryInterface(id,result);}
    catch(...){return winrt::to_hresult();}
}
extern "C" HRESULT WINAPI DllCanUnloadNow(){
    return g_session || winrt::get_module_lock() ? S_FALSE:S_OK;
}




