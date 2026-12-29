// The menu half, against a stand-in for JumpViewUI.dll: the same calls in the
// same order as the real one (docs/probes/taskbar-menu.md), with real XAML
// collection and event interfaces.
#pragma once
#include "link-smoke.h"
#include "menu-list.h"

namespace MenuSmoke {
using namespace LinkSmoke;
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::UI::Xaml::Controls::ItemClickEventArgs;
using winrt::Windows::UI::Xaml::Interop::IBindableVector;

enum class Kind { Tile, Pin, EndTask, Close };
struct Model {
    Kind kind;
};

inline std::wstring Take(void* text) {
    winrt::hstring owned;
    winrt::attach_abi(owned, text);
    return std::wstring(owned);
}

// SystemItemViewModel: owns its model and reads the name when created.
struct View : winrt::implements<View, IInspectable> {
    explicit View(Kind kind) : model{kind} { tooltip = Name(); }
    std::wstring Name() {
        switch (model.kind) {
            case Kind::EndTask: return Take(menu::EndTaskDisplayName_Hook(&model));
            case Kind::Close: return Take(menu::CloseDisplayName_Hook(&model));
            default: return model.kind == Kind::Tile ? L"tile" : L"pin";
        }
    }
    std::wstring Glyph() { return model.kind == Kind::Close ? Take(menu::CloseGlyph_Hook(&model)) : L""; }
    Model model;
    std::wstring tooltip;
};

struct Click : winrt::implements<Click, winrt::Windows::UI::Xaml::Controls::IItemClickEventArgs> {
    explicit Click(IInspectable item) : item(std::move(item)) {}
    IInspectable ClickedItem() const { return item; }
    IInspectable item;
};

struct Menu {
    std::vector<Kind> kinds{Kind::Tile, Kind::Pin, Kind::Close};
    IInspectable list{nullptr};
    unsigned builds = 0, sets = 0, dismissed = 0;
    std::vector<IInspectable> activated;

    void Open() { menu::Initialize_Hook(this, nullptr, nullptr); }
    IBindableVector Items() const { return list.as<IBindableVector>(); }
    View* At(uint32_t index) const { return winrt::get_self<View>(Items().GetAt(index)); }
    std::vector<std::wstring> Names() const {
        std::vector<std::wstring> names;
        for (uint32_t i = 0; i < Items().Size(); i++) names.push_back(At(i)->Name());
        return names;
    }
    void ClickAt(uint32_t index) {
        const ItemClickEventArgs args = winrt::make<Click>(Items().GetAt(index)).as<ItemClickEventArgs>();
        menu::OnItemClicked_Hook(this, nullptr, winrt::get_abi(args));
    }
};

inline void* Text(const wchar_t* text) { return winrt::detach_abi(winrt::hstring(text)); }
inline void Install() {
    menu::CloseDisplayName_Original = [](void*) { return Text(L"close"); };
    menu::CloseGlyph_Original = [](void*) { return Text(L"X"); };
    menu::EndTaskDisplayName_Original = [](void*) { return Text(L"end task"); };
    menu::SetSystemItems_Original = [](void* viewModel, void* items) {
        auto* self = static_cast<Menu*>(viewModel);
        self->sets++;
        winrt::copy_from_abi(self->list, items);
    };
    menu::Initialize_Original = [](void* viewModel, void*, void*) {
        auto* self = static_cast<Menu*>(viewModel);
        self->builds++;
        const IInspectable list = winrt::make<List>();
        const auto items = list.as<IBindableVector>();
        for (Kind kind : self->kinds) items.Append(winrt::make<View>(kind));
        menu::SetSystemItems_Hook(viewModel, winrt::get_abi(list));
    };
    menu::OnItemClicked_Original = [](void* frame, void*, void* args) {
        ItemClickEventArgs click{nullptr};
        winrt::copy_from_abi(click, args);
        static_cast<Menu*>(frame)->activated.push_back(click.ClickedItem());
    };
    menu::DismissView_Original = [](void* frame, bool completed) {
        Check(completed, "the menu must close as after Close window");
        static_cast<Menu*>(frame)->dismissed++;
    };
}

// Finds the server the way the menu does, through the taskbar window.
struct Taskbar {
    HWND hwnd = nullptr;
    Taskbar() {
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = DefWindowProcW;
        windowClass.hInstance = GetModuleHandleW(nullptr);
        windowClass.lpszClassName = L"Shell_TrayWnd";
        RegisterClassW(&windowClass);
        hwnd = CreateWindowExW(0, L"Shell_TrayWnd", nullptr, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, windowClass.hInstance, nullptr);
        Check(hwnd != nullptr, "taskbar window");
        Install();
    }
    ~Taskbar() { DestroyWindow(hwnd); }
};
inline const std::wstring& SuspendText() {
    static const std::wstring text = menu::LoadText(app::Action::Suspend);
    return text;
}
inline const std::wstring& ResumeText() {
    static const std::wstring text = menu::LoadText(app::Action::Resume);
    return text;
}
using Names = std::vector<std::wstring>;
}  // namespace MenuSmoke

static void TestMenuItemPlacement(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    Check(menu.Names() == Names{L"tile", L"pin", SuspendText(), L"close"}, "item is not above Close window");
    Check(menu.sets == 1, "the menu saw the first list");
    Check(menu.At(2)->tooltip == SuspendText() && menu.At(2)->Glyph() == L"\uE769" && menu.At(3)->Glyph() == L"X", "tooltip or icon");
    Menu developer;
    developer.kinds = {Kind::Tile, Kind::Pin, Kind::EndTask, Kind::Close};
    developer.Open();
    Check(developer.Names() == Names{L"tile", L"pin", SuspendText(), L"end task", L"close"}, "item is not above End task");
    Check(menu.Names() == Names{L"tile", L"pin", SuspendText(), L"close"}, "a second menu changed the first");
}

static void TestMenuClick(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    {
        Menu menu;
        menu.Open();
        menu.ClickAt(2);
        explorer.Finished();
        Check(menu.activated.empty(), "our item also closed the window");
        Check(menu.dismissed == 1 && Frozen(app.pid()), "the click did not suspend the app");
    }
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    Check(menu.Names() == Names{L"tile", L"pin", ResumeText(), L"close"} && menu.At(2)->Glyph() == L"\uE768", "no Resume for a suspended app");
    menu.ClickAt(2);
    explorer.Finished();
    Check(Running(app.pid()) && menu.dismissed == 1, "the click did not resume the app");
}

static void TestMenuOtherItems(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    for (uint32_t index : {0u, 1u, 3u}) menu.ClickAt(index);
    Check(menu.activated.size() == 3 && !menu.dismissed && menu.activated[2] == menu.Items().GetAt(3), "Windows' own items changed");
    menu::OnItemClicked_Hook(&menu, nullptr, winrt::get_abi(winrt::make<Click>(nullptr)));
    Check(menu.activated.size() == 4, "a click without an item was swallowed");
    Check(explorer.Clicks() == 0 && Running(app.pid()), "another item suspended the app");
}

// Every reason not to show the item leaves the menu exactly as Windows built it.
static void TestMenuWithoutItem(const std::wstring& fixture) {
    using namespace MenuSmoke;
    Install();
    const Names plain{L"tile", L"pin", L"close"};
    const auto unchanged = [&](const char* reason) {
        Regression::Scope scope(reason);
        Menu menu;
        menu.Open();
        Check(menu.builds == 1 && menu.sets == 1 && menu.Names() == plain, "the menu was changed");
    };
    unchanged("no taskbar");
    Taskbar taskbar;
    unchanged("mod not running in Explorer");
    Explorer explorer;
    unchanged("no target");
    explorer.server.SetTarget({});
    unchanged("pinned app that is not running");
    App protectedApp(L"one", CopyAs(fixture, L"Taskmgr.exe"));
    explorer.server.SetTarget(protectedApp.windows);
    unchanged("protected app");
}

// Items of closed menus are forgotten, whatever reuses their address.
static void TestMenuReleasesItems(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    winrt::weak_ref<IInspectable> view;
    void* model = nullptr;
    {
        explorer.server.SetTarget(app.windows);
        Menu menu;
        menu.Open();
        view = menu.Items().GetAt(2);
        model = &menu.At(2)->model;
        Check(menu::FindByModel(model).has_value(), "our item is not known");
    }
    Check(!view.get(), "the mod keeps the item of a closed menu alive");
    Check(Take(menu::CloseDisplayName_Hook(model)) == L"close", "a new Close window item was taken for ours");
    Check(menu::g_items.empty(), "the item of a closed menu is still listed");
}

// An exception out of Windows' own code must not leave the hooks mid-build.
static void TestMenuBuildFailure(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    const auto original = menu::Initialize_Original;
    menu::Initialize_Original = [](void*, void*, void*) { throw winrt::hresult_error(E_FAIL); };
    bool thrown = false;
    try {
        Menu menu;
        menu.Open();
    } catch (const winrt::hresult_error&) {
        thrown = true;
    }
    Check(thrown && !menu::t_build && !lifetime::g_calls, "a failed menu left the hooks in a build");
    menu::Initialize_Original = original;
    Menu menu;
    menu.Open();
    Check(menu.Names().size() == 4, "no item after a failed menu");
}

// "Close window" can be missing: then there is nothing to make the item from.
static void TestMenuWithoutClose(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.kinds = {Kind::Tile, Kind::Pin};
    menu.Open();
    Check(menu.Names() == Names{L"tile", L"pin"}, "the wrong item was copied");
}

static void TestMenuStops(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    Check(menu.Names().size() == 4, "no item");
    // Windhawk unloads on its own thread while the menu's thread keeps running.
    HANDLE unload = CreateThread(nullptr, 0, [](void*) -> DWORD { menu::StopAndRemoveItems(); return 0; }, nullptr, 0, nullptr);
    while (MsgWaitForMultipleObjects(1, &unload, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0) {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    }
    CloseHandle(unload);
    Check(menu.Names() == Names{L"tile", L"pin", L"close"}, "the open menu still has the item");
    Menu next;
    next.Open();
    Check(next.builds == 1 && next.Names() == Names{L"tile", L"pin", L"close"}, "an item was added while unloading");
}

// ---- What the mod takes from this Windows installation.
static void TestWindowsTexts(const std::wstring&) {
    using namespace MenuSmoke;
    Check(!SuspendText().empty() && !ResumeText().empty() && SuspendText() != ResumeText(), "Windows' own texts are missing");
    if (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ENGLISH) {
        Check(SuspendText() == L"Suspend process" && ResumeText() == L"Resume process", "the texts moved to other resource IDs");
    }
}

static void TestWindowsGlyphs(const std::wstring&) {
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT font = CreateFontW(16, 0, 0, 0, 0, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Segoe Fluent Icons");
    SelectObject(dc, font);
    for (app::Action action : {app::Action::Suspend, app::Action::Resume}) {
        WORD glyph = 0xFFFF;
        GetGlyphIndicesW(dc, menu::GlyphOf(action), 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS);
        Check(glyph != 0xFFFF, "icon missing from Windows' icon font");
    }
    DeleteDC(dc);
    DeleteObject(font);
}
