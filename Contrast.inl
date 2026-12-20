FrameworkElement FindTray(DependencyObject const& node, int depth = 0) {
    if (!node || depth > 12) {
        return nullptr;
    }
    if (winrt::get_class_name(node) == L"SystemTray.SystemTrayFrame") {
        return node.try_as<FrameworkElement>();
    }
    const auto count = Media::VisualTreeHelper::GetChildrenCount(node);
    for (int i = 0; i < count; ++i) {
        auto found = FindTray(Media::VisualTreeHelper::GetChild(node, i), depth + 1);
        if (found) {
            return found;
        }
    }
    return nullptr;
}

bool ScreenBounds(FrameworkElement const& element, HWND window, RECT& bounds) {
    const auto root = element.XamlRoot();
    const double width = element.ActualWidth();
    const double height = element.ActualHeight();
    if (!root || !(width > 0) || !(height > 0)) {
        return false;
    }
    const auto transform = element.TransformToVisual(nullptr);
    const auto box = transform.TransformBounds(
        {0, 0, static_cast<float>(width), static_cast<float>(height)});
    const double scale = root.RasterizationScale();
    POINT origin{};
    if (!ClientToScreen(window, &origin)) {
        return false;
    }
    bounds = {
        origin.x + static_cast<LONG>(std::floor(box.X * scale)),
        origin.y + static_cast<LONG>(std::floor(box.Y * scale)),
        origin.x + static_cast<LONG>(std::ceil((box.X + box.Width) * scale)),
        origin.y + static_cast<LONG>(std::ceil((box.Y + box.Height) * scale)),
    };
    return bounds.right > bounds.left && bounds.bottom > bounds.top;
}


enum class Role { Text, Chevron, Input, Control, Update };
using Bitmap = Media::Imaging::WriteableBitmap;

// Keep the native Source and its bindings intact. A non-interactive sibling is
// needed only while an image is displayed in the opposite monochrome color.
struct Artwork {
    Controls::Image layer{nullptr};
    IInspectable previousOpacity{nullptr};
    std::vector<uint32_t> original;
    int painted = -1;
    int width = 0;

    void Remove(Controls::Image const& image) {
        if (!layer) return;
        if (image && image.Opacity()==0) {
            if (previousOpacity == DependencyProperty::UnsetValue())
                image.ClearValue(UIElement::OpacityProperty());
            else if (previousOpacity) image.SetValue(UIElement::OpacityProperty(),previousOpacity);
        }
        layer.Opacity(0);
        if (auto grid=layer.Parent().try_as<Controls::Grid>()) {
            uint32_t slot=0;
            auto children=grid.Children();
            if (children.IndexOf(layer,slot)) children.RemoveAt(slot);
        }
        layer=nullptr;
        previousOpacity=nullptr;
        painted=-1;
    }
    bool Set(Controls::Image const& image,int next,bool update) {
        auto source=image.Source().try_as<Bitmap>();
        auto grid=image.Parent().try_as<Controls::Grid>();
        if (!source || !grid) { Remove(image); return false; }
        int w=source.PixelWidth(), h=source.PixelHeight();
        if (w<=0 || h<=0 || w>128 || h>128) { Remove(image); return false; }
        auto buffer=source.PixelBuffer();
        size_t count=static_cast<size_t>(w)*h;
        if (!buffer || buffer.Length()<count*4) { Remove(image); return false; }
        auto input=reinterpret_cast<const uint32_t*>(buffer.data());
        if (layer && layer.Parent()!=grid) Remove(image);
        if (painted==next && width==w && original.size()==count &&
            std::equal(original.begin(),original.end(),input)) return true;
        original.assign(input,input+count);
        width=w;
        auto changed=original;
        unsigned neutral=0, colored=0, transparent=0, opposite=0;
        for (auto& pixel:changed) {
            unsigned a=pixel>>24, r=(pixel>>16)&255, g=(pixel>>8)&255, b=pixel&255;
            if (a<8) { ++transparent; continue; }
            // BGRA8 premultiplied. Preserve chromatic pixels and status badges
            // bit for bit, including the anti-aliased edge of the red update dot.
            if (std::max({r,g,b})-std::min({r,g,b})>3) { ++colored; continue; }
            ++neutral;
            if (int(r+g+b > a*3/2)!=next) ++opposite;
            pixel=(a<<24)|(next ? a*0x010101u : 0u);
        }
        if (!transparent || neutral<5 || (!update && colored>count/20) ||
            (update && colored>count/2)) { Remove(image); return false; }
        if (opposite*2<neutral) { Remove(image); painted=next; return true; }
        Bitmap tint(w,h);
        auto dest=tint.PixelBuffer();
        if (!dest || dest.Length()<count*4) { Remove(image); return false; }
        memcpy(dest.data(),changed.data(),count*4);
        tint.Invalidate();
        if (!layer) {
            uint32_t index=0;
            auto siblings=grid.Children();
            if (!siblings.IndexOf(image,index)) return false;
            previousOpacity=image.ReadLocalValue(UIElement::OpacityProperty());
            if (previousOpacity!=DependencyProperty::UnsetValue() &&
                !previousOpacity.try_as<winrt::Windows::Foundation::IPropertyValue>()) return false;
            Controls::Image copy;
            copy.Name(L"SmartTaskbar.SystemGlyph");
            copy.IsHitTestVisible(false);
            copy.HorizontalAlignment(image.HorizontalAlignment());
            copy.VerticalAlignment(image.VerticalAlignment());
            copy.Margin(image.Margin());
            copy.Stretch(image.Stretch());
            copy.Width(image.ActualWidth());
            copy.Height(image.ActualHeight());
            Controls::Grid::SetRow(copy,Controls::Grid::GetRow(image));
            Controls::Grid::SetColumn(copy,Controls::Grid::GetColumn(image));
            copy.Source(tint);
            copy.Opacity(image.Opacity());
            siblings.InsertAt(index+1,copy);
            layer=copy;
            image.Opacity(0);
        } else {
            layer.Source(tint);
            layer.Width(image.ActualWidth());
            layer.Height(image.ActualHeight());
        }
        painted=next;
        return true;
    }
};
struct Line {
    winrt::weak_ref<FrameworkElement> node;
    Role role = Role::Text;
    bool underlay = false;
    std::unique_ptr<Artwork> art;
    Documents::TextHighlighter ink{nullptr};
    int color = -1;
    uint32_t length = 0;
    bool found = false;
    bool clock = false;
    void Reset() {
        auto element=node.get();
        if (art) {
            art->Remove(element ? element.try_as<Controls::Image>() : nullptr);
            art->painted=-1;
        }
        if (ink) {
            if (auto text = element.try_as<Controls::TextBlock>()) {
                auto list = text.TextHighlighters();
                uint32_t index = 0;
                if (list.IndexOf(ink,index)) list.RemoveAt(index);
            }
        }
        ink = nullptr;
        color = -1;
        length = 0;
    }
    void Set(int value) {
        auto element = node.get();
        if (!element || !element.XamlRoot()) return;
        // A 24 level deadband prevents repeated switching close to middle gray.
        int next = value >= 130 ? 0 : value <= 106 ? 1 :
                   color < 0 ? (value < 118 ? 1 : 0) : color;
        if (art) {
            color=art->Set(element.as<Controls::Image>(),next,role==Role::Update) ? next : -1;
            return;
        }
        auto text = element.as<Controls::TextBlock>();
        if (role!=Role::Text) {
            auto brush=text.Foreground().try_as<Media::SolidColorBrush>();
            if (!brush) { Reset(); return; }
            auto c=brush.Color();
            if (!c.A || std::max({c.R,c.G,c.B})-std::min({c.R,c.G,c.B})>8) {
                Reset();
                return;
            }
        }
        auto n = text.Text().size();
        if (!n) { Reset(); return; }
        auto list = text.TextHighlighters();
        uint32_t index = 0;
        if (color == next && n == length && ink && list.IndexOf(ink,index)) return;
        Reset();
        Documents::TextHighlighter item;
        item.Background(Media::SolidColorBrush(Colors::Transparent()));
        item.Foreground(Media::SolidColorBrush(next ? Colors::White() : Colors::Black()));
        item.Ranges().Append({0,static_cast<int32_t>(n)});
        list.Append(item);
        ink = item;
        length = n;
        color = next;
    }
};
struct Tray {
    HWND window;
    std::vector<Backdrop> backdrops;
    ULONGLONG nextGlass=0;
    winrt::weak_ref<FrameworkElement> root;
    std::vector<Line> lines;
    ULONGLONG discover = 0;
    unsigned revision = 0;
};
std::vector<Tray>& Trays() {
    static std::vector<Tray> data;
    return data;
}
void RestoreTray(Tray& tray) {
    for(auto& b:tray.backdrops)b.Restore();
    tray.backdrops.clear();
    tray.nextGlass=0;
    for (auto& line : tray.lines) {
        try { line.Reset(); } catch (...) {}
    }
    tray.lines.clear();
    tray.discover = 0;
    tray.revision++;
}
bool HasAlertDot(FrameworkElement const& image) {
    auto source=image.as<Controls::Image>().Source().try_as<Bitmap>();
    if (!source) return false;
    int w=source.PixelWidth(),h=source.PixelHeight();
    if (w<8 || h<8 || w>128 || h>128) return false;
    auto buffer=source.PixelBuffer();
    if (!buffer || buffer.Length()<static_cast<uint32_t>(w*h*4)) return false;
    auto data=buffer.data();
    unsigned red=0,gray=0;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        auto p=data+4*(y*w+x);
        if(p[3]<32) continue;
        if (x>=w/2 && y>=h/2 && p[2]>p[0]+40 && p[2]>p[1]+20) ++red;
        if (std::max({p[0],p[1],p[2]})-std::min({p[0],p[1],p[2]})<=3) ++gray;
    }
    return red>=3 && gray>=8;
}
bool UpdateIcon(FrameworkElement const& image) {
    for (DependencyObject parent=image;parent;parent=Media::VisualTreeHelper::GetParent(parent)) {
        auto e=parent.try_as<UIElement>();
        if (!e) continue;
        auto label=Automation::AutomationProperties::GetName(e);
        std::wstring_view name(label);
        if (name.find(L"Windows Update")!=name.npos ||
            name.find(L"Windows 更新")!=name.npos ||
            name.find(L"Windows更新")!=name.npos ||
            ((name.find(L"重启")!=name.npos || name.find(L"重新启动")!=name.npos ||
              name.find(L"更新")!=name.npos) && HasAlertDot(image))) return true;
        if (winrt::get_class_name(e)==L"SystemTray.NotifyIconView") break;
    }
    return false;
}
void Collect(Tray& tray, DependencyObject const& node, int depth = 0,
             Role role=Role::Text, bool underlay=false) {
    if (!node || depth>32) return;
    auto e=node.try_as<FrameworkElement>();
    if (e) {
        auto name=e.Name();
        if (e.Visibility()!=Visibility::Visible || name==L"SmartTaskbar.SystemGlyph" ||
            name==L"AccentOverlay") return;
        if (name==L"NonActivatableStack") role=Role::Input;
        if (name==L"ControlCenterButton") role=Role::Control;
        if (name==L"Underlay") underlay=true;
        if (winrt::get_class_name(e)==L"SystemTray.ChevronIconView") role=Role::Chevron;
        auto text=e.try_as<Controls::TextBlock>();
        auto image=e.try_as<Controls::Image>();
        if (text || image) {
            bool clock=name==L"TimeInnerTextBlock" || name==L"DateInnerTextBlock";
            if (clock) role=Role::Text;
            if (image) {
                if (role!=Role::Input) {
                    if (!UpdateIcon(e)) return;
                    role=Role::Update;
                }
                if (!image.Source().try_as<Bitmap>()) return;
            } else {
                auto content=text.Text();
                if (!clock && (content.empty() || content.size()>10)) return;
                if (role==Role::Text && !clock && content[0]>=0xe000 && content[0]<=0xf8ff)
                    return;
            }
            auto it=std::find_if(tray.lines.begin(),tray.lines.end(),
                [&](Line& line){return line.node.get()==e;});
            if (it==tray.lines.end()) {
                Line line;
                line.node=winrt::make_weak(e);
                line.clock=clock;
                line.role=role;
                line.underlay=underlay;
                if (image) line.art=std::make_unique<Artwork>();
                line.found=true;
                tray.lines.push_back(std::move(line));
            } else it->found=true;
            return;
        }
    }
    int count=Media::VisualTreeHelper::GetChildrenCount(node);
    for(int i=0;i<count;++i)
        Collect(tray,Media::VisualTreeHelper::GetChild(node,i),depth+1,role,underlay);
}
// Only screen rectangles and scalar observations cross the thread boundary.
// Never retain XAML objects on the sampling thread.
struct Area { size_t index; RECT box; int level = -1; };
struct Job { HWND bar; unsigned revision; RECT strip{}; std::vector<Area> areas; };
std::mutex g_mail;
std::vector<Job> g_queue, g_completed;
bool g_busy;
HANDLE g_quit, g_request, g_worker;
constexpr UINT kResult = WM_APP + 42;
uintptr_t samples, blackChanges, whiteChanges, maxPixels, darkIcons, lightIcons;

struct Scratch {
    HDC memory = CreateCompatibleDC(nullptr);
    HBITMAP bmp = nullptr;
    HGDIOBJ old = nullptr;
    void* bits = nullptr;
    LONG width = 0, height = 0;
    ~Scratch() {
        if (old) SelectObject(memory,old);
        if (bmp) DeleteObject(bmp);
        if (memory) DeleteDC(memory);
    }
    bool Reserve(LONG w,LONG h) {
        if (!memory || w <= 0 || h <= 0 || w > 1536 || h > 256) return false;
        if (bmp && width >= w && height >= h) return true;
        BITMAPINFO info{};
        auto& head = info.bmiHeader;
        head.biSize = sizeof(head);
        head.biWidth = std::max(w,width);
        head.biHeight = -std::max(h,height);
        head.biBitCount = 32;
        head.biPlanes = 1;
        void* pixels = nullptr;
        auto next = CreateDIBSection(memory,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if (!next) return false;
        auto prev = SelectObject(memory,next);
        if (!prev) { DeleteObject(next); return false; }
        if (bmp) DeleteObject(bmp);
        else old = prev;
        bmp = next;
        bits = pixels;
        width = head.biWidth;
        height = -head.biHeight;
        return true;
    }
    void Read(Job& job) {
        const RECT r = job.strip;
        LONG w = r.right-r.left, h = r.bottom-r.top;
        if (!Reserve(w,h)) return;
        HDC screen = GetDC(nullptr);
        if (!screen) return;
        BOOL ok = BitBlt(memory,0,0,w,h,screen,r.left,r.top,SRCCOPY);
        ReleaseDC(nullptr,screen);
        if (!ok || !GdiFlush()) return;
        auto p = static_cast<const uint32_t*>(bits);
        for (auto& area : job.areas) {
            RECT box{};
            if (!IntersectRect(&box,&area.box,&r)) continue;
            unsigned hist[256]{}, n=0;
            for (LONG y=box.top; y<box.bottom; y+=2)
                for (LONG x=box.left; x<box.right; x+=2) {
                    auto c = p[(y-r.top)*width + x-r.left];
                    auto v = (54*((c>>16)&255) + 183*((c>>8)&255) + 19*(c&255))>>8;
                    hist[v]++;
                    ++n;
                }
            // The median ignores isolated foreground text strokes.
            unsigned total = 0;
            for (int k=0; n && k<256; k++) {
                total += hist[k];
                if (total > n/2) { area.level = k; break; }
            }
        }
    }
};
DWORD WINAPI Worker(void*) {
    HANDLE events[] = {g_quit,g_request};
    Scratch scratch;
    while (WaitForMultipleObjects(2,events,FALSE,INFINITE)==WAIT_OBJECT_0+1) {
        std::vector<Job> jobs;
        {
            std::lock_guard lock(g_mail);
            jobs.swap(g_queue);
        }
        for (auto& job : jobs) scratch.Read(job);
        {
            std::lock_guard lock(g_mail);
            g_completed.swap(jobs);
            g_busy = false;
        }
        if (auto h = g_samplerWindow.load()) PostMessageW(h,kResult,0,0);
    }
    return 0;
}
bool VisibleBar(HWND h, RECT& r) {
    if (!IsWindowVisible(h) || !(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TOPMOST) ||
        !GetWindowRect(h,&r)) return false;
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST),&info)) return false;
    return r.bottom <= info.rcMonitor.bottom && r.top >= info.rcMonitor.top &&
           r.bottom-r.top >= 16 && r.bottom-r.top <= 256;
}
void Publish(HWND hwnd) {
    uintptr_t clear=0;
    for(auto& t:Trays()) if(!t.backdrops.empty()) ++clear;
    SetPropW(hwnd,L"YL.Glass",reinterpret_cast<HANDLE>(clear));
    SetPropW(hwnd,L"YL.Islands",reinterpret_cast<HANDLE>(Islands().size()));
    uintptr_t lines = 0, clocks = 0, icons = 0, updates = 0;
    for (auto& tray : Trays()) for (auto& line : tray.lines) {
        lines++;
        if (line.clock) clocks++;
        if (line.role!=Role::Text && !line.underlay) icons++;
        if (line.role==Role::Update) updates++;
    }
    SetPropW(hwnd,L"YL.Lines",reinterpret_cast<HANDLE>(lines));
    SetPropW(hwnd,L"YL.Clocks",reinterpret_cast<HANDLE>(clocks));
    SetPropW(hwnd,L"YL.Samples",reinterpret_cast<HANDLE>(samples));
    SetPropW(hwnd,L"YL.MaxPixels",reinterpret_cast<HANDLE>(maxPixels));
    SetPropW(hwnd,L"YL.Black",reinterpret_cast<HANDLE>(blackChanges));
    SetPropW(hwnd,L"YL.White",reinterpret_cast<HANDLE>(whiteChanges));
    SetPropW(hwnd,L"YL.Icons",reinterpret_cast<HANDLE>(icons));
    SetPropW(hwnd,L"YL.Update",reinterpret_cast<HANDLE>(updates));
    SetPropW(hwnd,L"YL.DarkIcons",reinterpret_cast<HANDLE>(darkIcons));
    SetPropW(hwnd,L"YL.LightIcons",reinterpret_cast<HANDLE>(lightIcons));
}
void Apply(HWND hwnd) {
    std::vector<Job> jobs;
    {
        std::lock_guard lock(g_mail);
        jobs.swap(g_completed);
    }
    for (auto& job : jobs) {
        RECT r{};
        if (!VisibleBar(job.bar,r)) continue;
        for (auto& tray : Trays()) {
            if (tray.window != job.bar || tray.revision != job.revision) continue;
            ++samples;
            maxPixels = std::max(maxPixels,static_cast<uintptr_t>(
                (job.strip.right-job.strip.left)*(job.strip.bottom-job.strip.top)));
            for (auto& a : job.areas) {
                if (a.level < 0 || a.index >= tray.lines.size()) continue;
                auto& line = tray.lines[a.index];
                auto before = line.color;
                try { line.Set(a.level); }
                catch (...) { tray.discover=0; continue; }
                if (line.role!=Role::Text && !line.underlay && before!=line.color && line.color>=0) {
                    if (line.color) ++lightIcons;
                    else ++darkIcons;
                }
                if (line.clock && before != line.color && line.color >= 0) {
                    if (line.color) whiteChanges++;
                    else blackChanges++;
                }
            }
        }
    }
    Publish(hwnd);
}
void Discover(Tray& tray,ULONGLONG now) {
    if (now < tray.discover) return;
    tray.discover = now + 1400;
    auto root = tray.root.get();
    if (!root || !root.XamlRoot()) {
        auto xaml = ReadRoot(tray.window);
        root = xaml ? FindTray(xaml.Content().try_as<DependencyObject>()) : nullptr;
        if (!root) return;
        tray.root = winrt::make_weak(root);
    }
    tray.revision++;
    for (auto& line : tray.lines) line.found = false;
    Collect(tray,root);
    std::erase_if(tray.lines,[](Line& line) {
        if (!line.found) line.Reset();
        return !line.found;
    });
    tray.discover = now + (tray.lines.empty() ? 1200 : 4000);
    Publish(g_samplerWindow.load());
}
void Tick() {
    auto& trays = Trays();
    static bool enabled=false;
    if(!ActiveEvent(kEnabled)) {
        if(enabled) {
            for(auto& t:trays) RestoreTray(t);
            Publish(g_samplerWindow.load());
        }
        enabled=false;
        return;
    }
    enabled=true;
    bool clear=ActiveEvent(kGlass);
    static ULONGLONG nextScan = 0;
    auto now = GetTickCount64();
    if (now >= nextScan) {
        nextScan = now + 2000;
        std::erase_if(trays,[](Tray& t) {
            if (IsWindow(t.window)) return false;
            RestoreTray(t);
            return true;
        });
        EnumThreadWindows(GetCurrentThreadId(),[](HWND hwnd,LPARAM)->BOOL {
            wchar_t cls[64]{};
            GetClassNameW(hwnd,cls,64);
            if (!wcscmp(cls,L"Shell_TrayWnd") || !wcscmp(cls,L"Shell_SecondaryTrayWnd")) {
                auto& v = Trays();
                try {
                    if (std::none_of(v.begin(),v.end(),[&](auto& t){return t.window==hwnd;}))
                        v.push_back(Tray{.window=hwnd});
                } catch (...) { return FALSE; }
            }
            return TRUE;
        },0);
        HIGHCONTRASTW hc{sizeof(hc)};
        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) &&
            (hc.dwFlags & HCF_HIGHCONTRASTON)) {
            for (auto& tray : trays) RestoreTray(tray);
            nextScan = now;
            return;
        }
    }
    {
        std::lock_guard lock(g_mail);
        if (g_busy) return;
    }
    std::vector<Job> jobs;
    for (auto& tray : trays) {
        RECT r{};
        if(!clear && !tray.backdrops.empty()) {
            for(auto& b:tray.backdrops)b.Restore();
            tray.backdrops.clear();
            tray.nextGlass=0;
            Publish(g_samplerWindow.load());
        }
        if(clear && now>=tray.nextGlass) {
            tray.nextGlass=now+1200;
            if(auto xaml=ReadRoot(tray.window)) {
                std::erase_if(tray.backdrops,[](auto& b) {return !b.node.get();});
                ClearSurface(xaml.Content(),tray.backdrops);
                if(!tray.backdrops.empty()) tray.nextGlass=now+5000;
            }
            Publish(g_samplerWindow.load());
        }
        bool visible = VisibleBar(tray.window,r);
        if (visible || !tray.discover) Discover(tray,now);
        if (!visible) continue;
        Job job{tray.window,tray.revision};
        for (size_t i=0; i<tray.lines.size(); ++i) {
            auto& line=tray.lines[i];
            auto text = line.node.get();
            RECT box{};
            if (!text || text.Visibility()!=Visibility::Visible ||
                (text.Opacity()<=0 && !(line.art && line.art->layer)) ||
                !ScreenBounds(text,tray.window,box)) {
                if (line.art && line.art->layer) line.Reset();
                continue;
            }
            if (line.role!=Role::Text) {
                // Pad glyphs so dense keyboard strokes can't flip the median.
                int dx=std::max(3L,(box.right-box.left)/4);
                InflateRect(&box,dx,dx);
            }
            RECT clipped{};
            if (!IntersectRect(&clipped,&box,&r)) continue;
            if (clipped.left < r.right-1536) continue;
            job.areas.push_back({i,clipped});
            UnionRect(&job.strip,&job.strip,&clipped);
        }
        if (!job.areas.empty()) jobs.push_back(std::move(job));
    }
    if (jobs.empty()) return;
    {
        std::lock_guard lock(g_mail);
        g_queue.swap(jobs);
        g_busy = true;
    }
    SetEvent(g_request);
}
void RestoreAll() {
    for (auto& tray : Trays()) RestoreTray(tray);
    std::vector<Tray>().swap(Trays());
}
LRESULT CALLBACK SamplerProc(HWND window,UINT msg,WPARAM wParam,LPARAM lParam) {
    if (msg==kResult || (msg==WM_TIMER && wParam==kSampleTimer)) {
        if (!g_unloading.load()) {
            try {
                if (msg==kResult) Apply(window);
                else {
                    Tick();
                    if (g_activePollMs.load()!=g_interval) {
                        g_interval=g_activePollMs.load();
                        SetTimer(window,kSampleTimer,g_interval,nullptr);
                    }
                }
            } catch (...) { /* a XAML island may be rebuilding */ }
        }
        return 0;
    }
    if (msg==WM_DESTROY) {
        KillTimer(window,kSampleTimer);
        RestoreAll();
        Islands().clear();
        RemovePropW(window,L"YL.Glass");
        RemovePropW(window,L"YL.Islands");
        for (auto key : {L"YL.Lines",L"YL.Clocks",L"YL.Samples",L"YL.MaxPixels",L"YL.Black",L"YL.White",
                         L"YL.Icons",L"YL.Update",L"YL.DarkIcons",L"YL.LightIcons"})
            RemovePropW(window,key);
        g_samplerWindow=nullptr;
    }
    return DefWindowProcW(window,msg,wParam,lParam);
}

void StartOnTaskbarThread() {
    std::lock_guard lock(g_samplerLifecycle);
    if (g_samplerWindow.load() || g_unloading.load()) {
        return;
    }
    HWND sampler = CreateWindowExW(0, kSamplerClass, L"", 0, 0, 0, 0, 0,
                                   HWND_MESSAGE, nullptr, g_module, nullptr);
    const UINT interval = g_activePollMs.load();
    if (!sampler || !SetTimer(sampler, kSampleTimer, interval, nullptr)) {
        if (sampler) {
            DestroyWindow(sampler);
        }
        
        return;
    }
    g_samplerWindow = sampler;
    g_interval = interval;
}


