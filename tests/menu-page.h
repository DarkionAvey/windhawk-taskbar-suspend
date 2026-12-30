// The taskbar's right-click menu as real XAML: a page with the list that
// JumpViewUI.dll's page has, in a window of the test's private desktop. Its rows
// have sizes of their own, so nothing the mod assumes can match by luck.
#pragma once
#include <windows.h>
#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Automation.Peers.h>
#include <winrt/Windows.UI.Xaml.Automation.Provider.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <windows.ui.xaml.hosting.desktopwindowxamlsource.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <thread>
#include <vector>
#include "app-fixture.h"

namespace MenuPage {
namespace xaml = winrt::Windows::UI::Xaml;
namespace controls = winrt::Windows::UI::Xaml::Controls;
using Names = std::vector<std::wstring>;

inline constexpr wchar_t kPage[] = LR"(
<UserControl xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation" xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" VerticalAlignment="Top">
  <ListView x:Name="SystemItemList" SelectionMode="None" IsItemClickEnabled="True">
    <ListView.ItemContainerStyle>
      <Style TargetType="ListViewItem">
        <Setter Property="MinHeight" Value="37"/><Setter Property="Margin" Value="5,1,5,2"/><Setter Property="Padding" Value="0"/>
        <Setter Property="HorizontalContentAlignment" Value="Stretch"/>
      </Style>
    </ListView.ItemContainerStyle>
    <ListView.ItemTemplate>
      <DataTemplate>
        <Grid>
          <FontIcon Glyph="&#xE8BB;" FontSize="15" Margin="13,0,0,0" HorizontalAlignment="Left"/>
          <TextBlock Text="{Binding}" FontSize="13" Margin="47,0,0,0" VerticalAlignment="Center"/>
        </Grid>
      </DataTemplate>
    </ListView.ItemTemplate>
  </ListView>
</UserControl>)";

inline void Pump() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
// Runs the thread's messages until something the program itself reports.
inline void PumpUntil(const std::function<bool()>& done, const char* what) {
    const ULONGLONG limit = GetTickCount64() + 10000;
    while (!done()) {
        Check(GetTickCount64() < limit, what);
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
        Pump();
    }
}

// An object of another apartment. Windows sizes the menu through one, and COM
// refuses to call it while the thread handles a message that another thread sent.
class Shell {
public:
    Shell() {
        winrt::com_ptr<IStream> stream;
        std::thread([&] {
            winrt::init_apartment();
            Check(SUCCEEDED(CoMarshalInterThreadInterfaceInStream(__uuidof(IPersist), winrt::make<Object>().get(), stream.put())), "marshal");
            SetEvent(m_ready);
            WaitForSingleObject(m_end, INFINITE);  // The apartment lives as long as the process.
        }).detach();
        WaitForSingleObject(m_ready, INFINITE);
        Check(SUCCEEDED(CoGetInterfaceAndReleaseStream(stream.detach(), __uuidof(IPersist), m_object.put_void())), "unmarshal");
    }
    HRESULT Call() const {
        CLSID id{};
        return m_object->GetClassID(&id);
    }

private:
    struct Object : winrt::implements<Object, IPersist, winrt::non_agile> {
        HRESULT __stdcall GetClassID(CLSID* id) noexcept override { *id = {}; return S_OK; }
    };
    HANDLE m_ready = CreateEventW(nullptr, TRUE, FALSE, nullptr), m_end = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    winrt::com_ptr<IPersist> m_object;
};

// One XAML window for the thread; menus take turns in it, as Windows does.
struct Host {
    xaml::Hosting::WindowsXamlManager manager = xaml::Hosting::WindowsXamlManager::InitializeForCurrentThread();
    xaml::Hosting::DesktopWindowXamlSource source;
    HWND hwnd = nullptr;
    Shell shell;
    Host() {
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = DefWindowProcW;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = L"menu-page";
        RegisterClassW(&windowClass);
        hwnd = CreateWindowExW(0, L"menu-page", nullptr, WS_POPUP | WS_VISIBLE, 0, 0, 330, 700, nullptr, nullptr, windowClass.hInstance, nullptr);
        const auto native = source.as<IDesktopWindowXamlSourceNative>();
        HWND island = nullptr;
        Check(hwnd && SUCCEEDED(native->AttachToWindow(hwnd)) && SUCCEEDED(native->get_WindowHandle(&island)), "XAML window");
        SetWindowPos(island, nullptr, 0, 0, 330, 700, SWP_SHOWWINDOW);
    }
};
inline Host& ThisHost() {
    static Host* host = new Host;  // Ends with the test's process.
    return *host;
}

inline xaml::FrameworkElement Load() {
    ThisHost();  // XAML starts with it.
    return xaml::Markup::XamlReader::Load(kPage).as<xaml::FrameworkElement>();
}

struct Page {
    Names rows{L"tile", L"pin", L"close"};
    xaml::FrameworkElement root = Load();
    controls::ListView list = root.FindName(L"SystemItemList").as<controls::ListView>();
    unsigned fills = 0, measures = 0, dismissed = 0;
    float height = 0;  // As Windows measured the menu last.
    std::vector<std::wstring> activated;

    Page() {
        // The rows slide in by default. The tests judge the menu at rest.
        list.ItemContainerTransitions(xaml::Media::Animation::TransitionCollection());
        // Windows binds the IDs of its commands to their rows.
        list.ContainerContentChanging([](const auto&, const controls::ContainerContentChangingEventArgs& args) {
            const auto text = winrt::unbox_value<winrt::hstring>(args.Item());
            xaml::Automation::AutomationProperties::SetAutomationId(args.ItemContainer(), text == L"close" ? L"Close" : text == L"end task" ? L"EndTask" : L"Other");
        });
        list.ItemClick([this](const auto&, const controls::ItemClickEventArgs& args) {
            activated.emplace_back(winrt::unbox_value<winrt::hstring>(args.ClickedItem()));
        });
        All().push_back(this);
        ThisHost().source.Content(root);
    }
    ~Page() {
        std::erase(All(), this);
        if (ThisHost().source.Content() == root) ThisHost().source.Content(nullptr);
    }
    Page(const Page&) = delete;
    static std::vector<Page*>& All() {
        static std::vector<Page*> all;
        return all;
    }
    void* Frame() const { return winrt::get_abi(root.as<controls::UserControl>()); }
    static Page& Of(void* frame) {
        for (Page* page : All()) if (page->Frame() == frame) return *page;
        throw std::runtime_error("a call for an unknown menu");
    }
    // What Windows' own functions do.
    void Fill() {
        fills++;
        list.Items().Clear();
        for (const std::wstring& row : rows) list.Items().Append(winrt::box_value(row));
    }
    void Measure() {
        if (FAILED(ThisHost().shell.Call())) return;  // Windows only logs this. The menu keeps its size.
        root.Measure({INFINITY, INFINITY});
        height = root.DesiredSize().Height;
        measures++;
    }

    controls::Button Item() const {
        for (const auto& place : {list.Footer(), list.Header()}) {
            const auto layer = place.try_as<controls::Canvas>();
            if (layer && layer.Children().Size()) return layer.Children().GetAt(0).as<controls::Button>();
        }
        return nullptr;
    }
    template <typename T> T Part(uint32_t index) const { return Item().Content().as<controls::Grid>().Children().GetAt(index).as<T>(); }
    std::wstring Text() const { return Item() ? std::wstring(Part<controls::TextBlock>(1).Text()) : L""; }
    std::wstring Glyph() const { return Item() ? std::wstring(Part<controls::FontIcon>(0).Glyph()) : L""; }
    Names Rows() const {
        Names names;
        for (const auto& row : list.Items()) names.emplace_back(winrt::unbox_value<winrt::hstring>(row));
        return names;
    }
    // As Narrator or a mouse presses the button.
    void Press() {
        const auto peer = xaml::Automation::Peers::FrameworkElementAutomationPeer::CreatePeerForElement(Item());
        const unsigned before = dismissed;
        peer.as<xaml::Automation::Provider::IInvokeProvider>().Invoke();
        PumpUntil([&] { return dismissed > before; }, "the click did not close the menu");
    }
    // A key press for the window that has the keyboard, handled by XAML itself.
    // SendInput only reaches the user's own desktop.
    void Key(WORD key) {
        const HWND target = GetFocus();
        Check(target != nullptr, "no window has the keyboard");
        const LPARAM scan = LPARAM(MapVirtualKeyW(key, MAPVK_VK_TO_VSC)) << 16 | LPARAM(key == VK_UP || key == VK_DOWN) << 24 | 1;
        PostMessageW(target, WM_KEYDOWN, key, scan);
        PostMessageW(target, WM_KEYUP, key, scan | 0xC0000000);
        Pump();
    }
    std::wstring Focused() const {
        const auto focused = xaml::Input::FocusManager::GetFocusedElement(root.XamlRoot());
        if (Item() && focused == Item()) return L"ours";
        const auto row = focused.try_as<controls::ListViewItem>();
        const int index = row ? list.IndexFromContainer(row) : -1;
        return index < 0 ? L"" : Rows()[index];
    }
    // Until Windows' rows, and with them ours, have their places.
    void Settle() {
        const unsigned expected = Item() ? 1 : 0;
        const unsigned before = measures;
        PumpUntil([&] {
            const auto last = list.ContainerFromIndex(list.Items().Size() - 1).try_as<xaml::FrameworkElement>();
            return last && last.ActualHeight() > 0 && measures >= before + expected;
        }, "the menu got no layout");
        root.UpdateLayout();
    }
    // The names from top to bottom as they are on the screen, ours included.
    Names Shown() const {
        std::vector<std::pair<float, std::wstring>> places;
        const auto add = [&](const xaml::UIElement& element, std::wstring name) { places.emplace_back(element.TransformToVisual(root).TransformPoint({0, 0}).Y, std::move(name)); };
        const Names names = Rows();
        for (uint32_t i = 0; i < names.size(); i++) add(list.ContainerFromIndex(i).as<xaml::UIElement>(), names[i]);
        if (Item() && Item().Opacity() == 1) add(Item(), L"ours");
        std::ranges::sort(places);
        Names result;
        for (auto& place : places) result.push_back(place.second);
        return result;
    }
};
}  // namespace MenuPage
