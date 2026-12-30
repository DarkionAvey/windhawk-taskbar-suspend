// The menu half in a real XAML page (menu-page.h). Only the three functions of
// JumpViewUI.dll are stand-ins: filling, measuring and closing the menu.
#pragma once
#include "link-smoke.h"
#include "menu-page.h"

namespace MenuSmoke {
using namespace LinkSmoke;
using MenuPage::Names;

struct Menu : MenuPage::Page {
    void Open() { menu::OnContentsChanged_Hook(Frame(), nullptr, nullptr); }
};
inline void Install() {
    menu::g_frameInterface = winrt::guid_of<MenuPage::controls::IUserControl>();
    menu::OnContentsChanged_Original = [](void* frame, void*, void*) { MenuPage::Page::Of(frame).Fill(); };
    menu::UpdateWindowProperties = [](void* frame) { MenuPage::Page::Of(frame).Measure(); };
    menu::DismissView_Original = [](void* frame, bool completed) {
        Check(completed, "the menu must close as after Close window");
        MenuPage::Page::Of(frame).dismissed++;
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
inline bool Near(double a, double b) { return std::abs(a - b) < 1; }
}  // namespace MenuSmoke

// The item looks like Windows' rows, whose sizes the mod cannot know.
static void TestMenuItemPlacement(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    Check(menu.Text() == SuspendText() && menu.Glyph() == L"\uE769", "no item, or a wrong text or icon");
    Check(menu.Rows() == menu.rows && menu.fills == 1, "Windows' own rows changed");
    menu.Settle();
    const auto button = menu.Item();
    const auto row = menu.list.ContainerFromIndex(2).as<MenuPage::controls::ListViewItem>();
    const menu::Parts ours(button), theirs(row);
    Check(Near(button.ActualHeight(), row.ActualHeight()) && Near(button.ActualWidth(), row.ActualWidth()), "the item has another size than the rows");
    Check(ours.glyph && ours.name && theirs.glyph && theirs.name, "icon or name not found");
    const auto left = [&](const auto& part) { return menu::PlaceIn(part, menu.list).X; };
    Check(Near(left(ours.glyph), left(theirs.glyph)) && Near(left(ours.name), left(theirs.name)), "icon or name out of line");
    Check(menu.Shown() == Names{L"tile", L"pin", L"ours", L"close"}, "the item is not above Close window");
    // All rows, ours too, are the same distance apart, and only ours is where it is.
    std::vector<float> tops;
    for (uint32_t i : {0u, 1u}) tops.push_back(menu::PlaceIn(menu.list.ContainerFromIndex(i).as<MenuPage::xaml::UIElement>(), menu.list).Y);
    tops.push_back(menu::PlaceIn(button, menu.list).Y);
    tops.push_back(menu::PlaceIn(row, menu.list).Y);
    for (size_t i = 2; i < tops.size(); i++) Check(Near(tops[i] - tops[i - 1], tops[1] - tops[0]), "the item is out of step with the rows");
    const auto at = button.TransformToVisual(nullptr);
    for (const float y : {1.f, float(button.ActualHeight()) - 1}) {
        const auto point = at.TransformPoint({40, y});
        bool hit = false;
        for (const auto& element : MenuPage::xaml::Media::VisualTreeHelper::FindElementsInHostCoordinates(point, menu.root)) {
            hit |= element == button;
            Check(!element.try_as<MenuPage::controls::ListViewItem>(), "a click on our item reaches a row of Windows");
        }
        Check(hit, "a click does not reach the item");
    }
    menu::ForEachChild<MenuPage::controls::Primitives::ListViewItemPresenter>(row, [&](const auto& presenter) {
        Check(presenter.PointerOverBackground() != nullptr, "a row without a color under the mouse");
        Check(MenuPage::xaml::VisualStateManager::GoToState(button, L"PointerOver", false), "no state for the mouse");
        unsigned matches = 0;
        menu::ForEachChild<MenuPage::controls::ContentPresenter>(button, [&](const auto& part) { matches += part.Background() == presenter.PointerOverBackground(); });
        Check(matches == 1 && button.CornerRadius().TopLeft == presenter.CornerRadius().TopLeft, "another color or corner under the mouse than the rows");
    });
    Check(ours.name.FontSize() == theirs.name.FontSize() && ours.glyph.FontSize() == theirs.glyph.FontSize(), "wrong font size");
    menu.rows = {L"tile", L"pin", L"end task", L"close"};
    menu.Open();
    menu.Settle();
    Check(menu.Shown() == Names{L"tile", L"pin", L"ours", L"end task", L"close"}, "the item is not above End task");
}

// Windows wakes the menu's process only for a menu, so the mod can start after
// that menu was filled and measured.
static void TestMenuOpenBeforeTheMod(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Fill();
    menu.Settle();
    menu.Measure();
    const float before = menu.height;
    menu::OfferInOpenMenu(MenuPage::ThisHost().source.Content());
    menu.Settle();
    Check(menu.Shown() == Names{L"tile", L"pin", L"ours", L"close"} && menu.fills == 1, "the open menu has no item");
    Check(Near(menu.height, before * 4 / 3), "the open menu did not grow for the item");
    menu::OfferInOpenMenu(MenuPage::ThisHost().source.Content());
    menu.Settle();
    Check(menu::g_items.size() == 1 && Near(menu.height, before * 4 / 3), "the item was added twice");
    menu.Press();
    explorer.Finished();
    Check(Frozen(app.pid()), "the item in the open menu does nothing");
    // Nothing to look into, as when no menu was open yet.
    menu::OfferInOpenMenu(nullptr);
    menu::OfferInOpenMenu(MenuPage::controls::Grid());
}

// The menu has room for the item and nothing more, however often it is filled
// and whichever number of rows it had before.
static void TestMenuHeight(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    const auto heightOf = [](const Names& rows) {
        MenuPage::Page plain;
        plain.rows = rows;
        plain.Fill();
        plain.Settle();
        plain.Measure();
        return plain.height;
    };
    const float four = heightOf({L"a", L"b", L"c", L"close"}), three = heightOf({L"a", L"b", L"close"}), six = heightOf({L"a", L"b", L"c", L"d", L"e", L"close"});
    Check(three > 0 && four > three, "the page does not measure its rows");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    for (int fill = 0; fill < 3; fill++) {
        Regression::Scope scope("fill " + std::to_string(fill));
        menu.Open();
        menu.Measure();
        menu.Settle();
        Check(Near(menu.height, four), "empty space in the menu: " + std::to_string(menu.height) + " instead of " + std::to_string(four));
    }
    menu.rows = {L"a", L"b", L"c", L"d", L"close"};
    menu.Open();
    menu.Settle();
    Check(Near(menu.height, six), "wrong height with more rows");
    explorer.server.SetTarget({});
    menu.rows = {L"a", L"b", L"close"};
    menu.Open();
    menu.Settle();
    menu.Measure();
    Check(!menu.Item() && Near(menu.height, three), "space is left where the item was");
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
        menu.Settle();
        menu.Press();
        explorer.Finished();
        Check(menu.activated.empty(), "our item also ran a command of Windows");
        Check(menu.dismissed == 1 && Frozen(app.pid()), "the click did not suspend the app");
    }
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    Check(menu.Text() == ResumeText() && menu.Glyph() == L"\uE768", "no Resume for a suspended app");
    menu.Press();
    explorer.Finished();
    Check(Running(app.pid()) && menu.dismissed == 1, "the click did not resume the app");
}

// A menu that opens with our item focused would suspend the app on Enter.
static void TestMenuFocus(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    SetFocus(FindWindowExW(MenuPage::ThisHost().hwnd, nullptr, nullptr, nullptr));
    menu.list.Focus(MenuPage::xaml::FocusState::Programmatic);
    MenuPage::Pump();
    const auto focused = MenuPage::xaml::Input::FocusManager::GetFocusedElement(menu.root.XamlRoot());
    Check(focused != nullptr, "nothing has the focus");
    Check(focused != menu.Item(), "the menu opens with our item focused");
    Check(menu.Item().IsTabStop() && menu.Item().Focus(MenuPage::xaml::FocusState::Keyboard), "the keyboard cannot reach the item");
    // A first row that cannot have the focus must not leave it on our item.
    const auto row = [&](uint32_t index) { return menu.list.ContainerFromIndex(index).as<MenuPage::controls::ListViewItem>(); };
    Check(row(2).Focus(MenuPage::xaml::FocusState::Keyboard), "no focus");
    row(0).IsEnabled(false);
    menu.Item().Focus(MenuPage::xaml::FocusState::Programmatic);
    MenuPage::Pump();
    Check(menu.Focused() == L"pin", "the focus did not go to the first usable row");
    // From an element outside the rows: disabling a focused row moves the focus.
    const MenuPage::controls::Button outside;
    menu.list.Header(outside);
    menu.root.UpdateLayout();
    Check(outside.Focus(MenuPage::xaml::FocusState::Keyboard), "no focus");
    MenuPage::Pump();
    row(1).IsEnabled(false);
    row(2).IsEnabled(false);
    menu.Item().Focus(MenuPage::xaml::FocusState::Programmatic);
    MenuPage::Pump();
    Check(MenuPage::xaml::Input::FocusManager::GetFocusedElement(menu.root.XamlRoot()) == outside, "the item took the focus of a menu without usable rows");
}

// A list gives its rows to other commands when it changes while it is open.
static void TestMenuChangesWhileOpen(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    const auto heightOf = [](const Names& rows) {
        MenuPage::Page plain;
        plain.rows = rows;
        plain.Fill();
        plain.Settle();
        plain.Measure();
        return plain.height;
    };
    const float four = heightOf({L"a", L"b", L"c", L"close"});
    const float five = heightOf({L"a", L"b", L"c", L"d", L"close"});
    Menu menu;
    menu.Open();
    menu.Settle();
    // The rows change without a call of our hook.
    menu.rows = {L"end task", L"tile", L"pin", L"close"};
    menu.Fill();
    menu.Settle();
    Check(menu.Shown() == Names{L"ours", L"end task", L"tile", L"pin", L"close"}, "the item did not move with End task");
    Check(Near(menu.height, five), "a changed menu has the wrong height");
    // Nothing to be above: no item, no gap, and nothing for the keyboard.
    menu.rows = {L"tile", L"pin", L"other", L"more"};
    menu.Fill();
    MenuPage::PumpUntil([&] {
        const auto row = menu.list.ContainerFromIndex(3).try_as<MenuPage::xaml::FrameworkElement>();
        return row && row.ActualHeight() > 0;
    }, "no rows");
    menu.root.UpdateLayout();
    menu.Measure();
    Check(menu.Shown() == menu.rows && Near(menu.height, four), "a gap without an item");
    Check(!menu.Item().Focus(MenuPage::xaml::FocusState::Keyboard), "the keyboard reaches an item that is not shown");
}

// Windows' menu has to be left as it was when the item cannot be placed.
static void TestMenuPlacementFailure(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Fill();
    menu.Settle();
    menu.Measure();
    const float before = menu.height;
    static decltype(menu::UpdateWindowProperties) measure;
    measure = std::exchange(menu::UpdateWindowProperties, [](void*) {
        menu::UpdateWindowProperties = measure;
        throw winrt::hresult_error(E_FAIL);
    });
    menu.Open();
    MenuPage::PumpUntil([&] { return menu::g_items.empty(); }, "a failed item is still listed");
    Check(!menu.list.Footer() && menu.Shown() == menu.rows && Near(menu.height, before), "a failed item left something in the menu");
}

// The mod can be turned off while the menu adds its item.
static void TestMenuStopsWhileAdding(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Menu menu;
    menu.Fill();
    menu.Settle();
    menu::g_stopping = true;
    menu::Insert(menu.Frame(), {1, app::Action::Suspend}, SuspendText());
    Check(!menu.Item() && menu::g_items.empty(), "an item was added while unloading");
    Check(!lifetime::g_handlers, "a handler is left");
    menu::g_stopping = false;
    // A handler left on the list would move the focus to this button.
    const MenuPage::controls::Button other;
    menu.list.Header(other);
    menu.root.UpdateLayout();
    const auto row = [&](uint32_t index) { return menu.list.ContainerFromIndex(index).as<MenuPage::controls::ListViewItem>(); };
    menu::g_items.push_back({.frame = menu.Frame(), .list = menu.list, .button = other, .below = row(1), .thread = GetCurrentThreadId()});
    SetFocus(FindWindowExW(MenuPage::ThisHost().hwnd, nullptr, nullptr, nullptr));
    Check(row(0).Focus(MenuPage::xaml::FocusState::Keyboard), "no focus");
    MenuPage::Pump();
    menu.Key(VK_DOWN);
    menu::g_items.clear();
    Check(menu.Focused() == L"pin", "the list still calls the mod");
}

// The arrow keys visit the rows in the order in which they are shown.
static void TestMenuArrowKeys(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.rows = {L"tile", L"pin", L"end task", L"close"};
    menu.Open();
    menu.Settle();
    SetFocus(FindWindowExW(MenuPage::ThisHost().hwnd, nullptr, nullptr, nullptr));
    const auto row = [&](uint32_t index) { return menu.list.ContainerFromIndex(index).as<MenuPage::controls::ListViewItem>(); };
    const auto press = [&](WORD key, const Names& expected) {
        for (const std::wstring& name : expected) {
            menu.Key(key);
            const std::wstring focused = menu.Focused();
            const std::string text = "an arrow key went to '" + std::string(focused.begin(), focused.end()) + "' instead of '" + std::string(name.begin(), name.end()) + "'";
            Check(focused == name, text.c_str());
        }
    };
    Check(row(0).Focus(MenuPage::xaml::FocusState::Keyboard) && menu.Focused() == L"tile", "the first row has no focus");
    press(VK_DOWN, {L"pin", L"ours", L"end task", L"close"});
    press(VK_UP, {L"end task", L"ours", L"pin", L"tile"});
    // Rows that cannot be used are passed over, next to our item too.
    row(1).IsEnabled(false);
    press(VK_DOWN, {L"ours"});
    press(VK_UP, {L"tile"});
    row(1).IsEnabled(true);
    row(2).IsEnabled(false);
    press(VK_DOWN, {L"pin", L"ours", L"close"});
    press(VK_UP, {L"ours"});
    row(2).IsEnabled(true);
    Check(menu.activated.empty() && !Frozen(app.pid()), "moving the focus ran a command");
    menu.Key(VK_RETURN);
    MenuPage::PumpUntil([&] { return menu.dismissed > 0; }, "Enter does not press the item");
    explorer.Finished();
    Check(Frozen(app.pid()) && menu.activated.empty(), "Enter on the item did something else than suspend");
    // Without our item, the keys are Windows' own again.
    menu::RemoveItems(nullptr, true);
    Check(row(1).Focus(MenuPage::xaml::FocusState::Keyboard), "no focus");
    MenuPage::Pump();  // The list learns of its focus by an event.
    press(VK_DOWN, {L"end task"});
}

// Another mod, such as a volume slider, may use the header of the same list.
static void TestMenuSharedWithAnotherMod(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    const MenuPage::controls::Slider slider;
    const MenuPage::controls::TextBlock other;
    menu.list.Header(slider);
    menu.Open();
    menu.Settle();
    Check(menu.list.Header() == slider && menu.Text() == SuspendText(), "the other mod's header changed, or no item");
    menu.list.Footer(other);
    menu.Open();
    Check(menu.list.Header() == slider && menu.list.Footer() == other && !menu.Item(), "another mod's element was replaced");
    menu.list.Footer(nullptr);
    menu.Open();
    menu::RemoveItems(nullptr, true);
    Check(menu.list.Header() == slider && !menu.list.Footer(), "removing our item changed the other mod's");
}

// Every reason not to show the item leaves the menu exactly as Windows built it.
static void TestMenuWithoutItem(const std::wstring& fixture) {
    using namespace MenuSmoke;
    Install();
    const auto unchanged = [&](const char* reason) {
        Regression::Scope scope(reason);
        Menu menu;
        menu.Open();
        Check(menu.fills == 1 && !menu.list.Header() && !menu.list.Footer() && menu.Rows() == menu.rows, "the menu was changed");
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
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    const MenuPage::controls::Grid foreign;  // A future Windows with another page.
    menu::OnContentsChanged_Original = [](void*, void*, void*) {};
    menu::OnContentsChanged_Hook(winrt::get_abi(foreign.as<winrt::Windows::Foundation::IInspectable>()), nullptr, nullptr);
    Check(menu::g_items.empty() && !foreign.Children().Size(), "an unknown page was changed");
}

// The mod does not keep closed menus alive.
static void TestMenuReleasesItems(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    winrt::weak_ref<MenuPage::controls::Button> button;
    {
        Menu menu;
        menu.Open();
        menu.Settle();
        button = menu.Item();
        Check(menu::g_items.size() == 1, "our item is not known");
    }
    MenuPage::PumpUntil([&] { return !button.get(); }, "the mod keeps the item of a closed menu alive");
    Menu next;
    next.Open();
    Check(menu::g_items.size() == 1, "the item of a closed menu is still listed");
}

// XAML can keep a button longer than its list. Its handlers are code of the mod,
// so unloading still has to know it.
static void TestMenuKeepsTrackOfButtons(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    // The next page exists before the old one goes, so it cannot get its address.
    std::optional<Menu> menu(std::in_place);
    menu->Open();
    menu->Settle();
    const MenuPage::controls::Button kept = menu->Item();
    const winrt::weak_ref<MenuPage::controls::ListView> list = menu->list;
    Menu next;
    menu.reset();
    MenuPage::PumpUntil([&] { return !list.get(); }, "the list of a closed menu is still there");
    next.Open();
    next.Settle();
    Check(menu::g_items.size() == 2 && menu::FindItem(kept), "a button that still calls the mod was forgotten");
    menu::RemoveItems(nullptr, true);
    Check(menu::g_items.empty() && !next.Item(), "an item is left");
    MenuPage::PumpUntil([] { return !lifetime::g_handlers; }, "XAML still has handlers of removed items");
}

// Unloads on a thread of its own, as Windhawk does.
struct Unloading {
    HANDLE thread = CreateThread(nullptr, 0, [](void*) -> DWORD { menu::StopAndRemoveItems(); return 0; }, nullptr, 0, nullptr);
    ~Unloading() { CloseHandle(thread); }
    bool Waits(DWORD time) const { return WaitForSingleObject(thread, time) == WAIT_TIMEOUT; }
    void Finish() const { MenuPage::PumpUntil([&] { return !Waits(0); }, "unloading does not finish"); }
};

// Unloading cannot reach an item. It must wait, because the item still has the
// mod's handlers, and the item must do nothing. The next filling removes it.
static void TestMenuOutOfReach(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    menu::g_items[0].window = HWND_MESSAGE;
    Unloading unloading;
    MenuPage::PumpUntil([] { return menu::g_stopping.load(); }, "unloading did not start");
    const auto peer = MenuPage::xaml::Automation::Peers::FrameworkElementAutomationPeer::CreatePeerForElement(menu.Item());
    bool clicked = false;
    menu.Item().Click([&](const auto&, const auto&) { clicked = true; });
    peer.as<MenuPage::xaml::Automation::Provider::IInvokeProvider>().Invoke();
    MenuPage::PumpUntil([&] { return clicked; }, "no click");
    Check(!menu.dismissed && Running(app.pid()), "an item of a mod that is off still acts");
    Check(unloading.Waits(300) && lifetime::g_handlers == 4, "the mod unloads while the menu has its handlers");
    menu.Open();
    unloading.Finish();
    Check(!menu.Item() && menu::g_items.empty() && !lifetime::g_handlers, "the item stayed in the menu");
}

// One part of the removal fails. The others still happen, and the item stays
// listed until the rest is done.
static void TestMenuRemovalFailure(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    const auto margin = [&] { return menu.list.ContainerFromIndex(2).as<MenuPage::controls::ListViewItem>().Margin().Top; };
    Check(margin() > 30, "no gap for the item");
    const auto footer = MenuPage::controls::ListViewBase::FooterProperty();
    const auto token = menu.list.RegisterPropertyChangedCallback(footer, [](const auto&, const auto&) { throw winrt::hresult_error(E_FAIL); });
    Check(!menu::RemoveItems(nullptr, true), "the failure was not noticed");
    menu.list.UnregisterPropertyChangedCallback(footer, token);
    Check(margin() == 1, "one failure stopped the rest of the removal");
    MenuPage::PumpUntil([] { return !lifetime::g_handlers; }, "a failure left a handler");
    Check(menu::g_items.size() == 1 && !menu::FindItem([](const menu::Item&) { return true; }), "the rest of the item was forgotten or still acts");
    menu.Open();
    menu.Settle();
    Check(menu::g_items.size() == 1 && menu.Text() == SuspendText() && margin() > 30, "no item after a failed removal");
    Check(menu::RemoveItems(nullptr, true) && menu::g_items.empty() && margin() == 1, "the second item stayed");
}

// The menu closes for good while its new size is still queued.
static void TestMenuClosesBeforeResize(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    std::optional<Menu> menu(std::in_place);
    menu->Open();
    menu->Settle();
    const winrt::weak_ref<MenuPage::xaml::FrameworkElement> page = menu->root;
    const winrt::weak_ref<MenuPage::controls::Button> button = menu->Item();
    Check(menu::RemoveItems(nullptr, true) && lifetime::g_handlers, "no size is queued");
    menu.reset();
    MenuPage::PumpUntil([] { return !lifetime::g_handlers; }, "a queued handler is left");
    MenuPage::PumpUntil([&] { return !page.get() && !button.get(); }, "the mod keeps a closed menu alive");
}

// The menu's thread ended before the mod is turned off. Nothing can call the mod
// any more, so there is nothing to wait for.
static void TestMenuThreadGone(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    std::string failure;
    std::thread([&] {
        try {
            winrt::init_apartment(winrt::apartment_type::single_threaded);
            winrt::weak_ref<MenuPage::controls::Button> button;
            {
                Menu menu;
                menu.Open();
                menu.Settle();
                button = menu.Item();
            }
            MenuPage::PumpUntil([&] { return !button.get() && !lifetime::g_handlers; }, "the closed menu is still there");
        } catch (const std::exception& error) {
            failure = error.what();
        }
    }).join();
    Check(failure.empty(), failure);
    Check(menu::g_items.size() == 1 && !IsWindow(menu::g_items[0].window), "the thread left no item behind");
    Unloading().Finish();
}

// The mod must not go before a menu whose thread hangs. It removes the item once
// the thread works again.
static void TestMenuThreadHangs(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    const HWND window = menu::g_items[0].window;
    Unloading unloading;
    // This thread takes no messages here, until Windows itself calls it hung.
    const ULONGLONG limit = GetTickCount64() + 20000;
    while (!IsHungAppWindow(window) && GetTickCount64() < limit) Sleep(50);
    Check(IsHungAppWindow(window), "Windows does not take the thread for hung");
    Check(unloading.Waits(1000) && menu.Item() && lifetime::g_handlers == 4, "the mod unloads while a hung menu has its handlers");
    unloading.Finish();
    Check(!menu.Item() && menu::g_items.empty() && !lifetime::g_handlers, "the item stayed in the menu");
}

// An exception out of Windows' own code passes through and breaks nothing.
static void TestMenuBuildFailure(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    const auto original = menu::OnContentsChanged_Original;
    menu::OnContentsChanged_Original = [](void*, void*, void*) { throw winrt::hresult_error(E_FAIL); };
    bool thrown = false;
    Menu menu;
    try {
        menu.Open();
    } catch (const winrt::hresult_error&) {
        thrown = true;
    }
    Check(thrown && !lifetime::g_calls, "a failed menu left a hook counted");
    menu::OnContentsChanged_Original = original;
    menu.Open();
    menu.Settle();
    Check(menu.Text() == SuspendText() && menu::g_items.size() == 1, "no item after a failed menu");
}

static void TestMenuStops(const std::wstring&) {
    using namespace MenuSmoke;
    Taskbar taskbar;
    Explorer explorer;
    App app(L"one");
    explorer.server.SetTarget(app.windows);
    Menu menu;
    menu.Open();
    menu.Settle();
    Check(menu.Item() != nullptr, "no item");
    // Windhawk unloads on its own thread while the menu's thread keeps running.
    HANDLE unload = CreateThread(nullptr, 0, [](void*) -> DWORD { menu::StopAndRemoveItems(); return 0; }, nullptr, 0, nullptr);
    while (MsgWaitForMultipleObjects(1, &unload, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0) MenuPage::Pump();
    CloseHandle(unload);
    Check(!menu.list.Header() && !menu.list.Footer() && menu.Rows() == menu.rows, "the open menu still has the item");
    MenuPage::Page plain;
    plain.Fill();
    plain.Settle();
    plain.Measure();
    Check(menu.measures == 2 && Near(menu.height, plain.height), "turning the mod off left a gap in the open menu");
    Menu next;
    next.Open();
    Check(next.fills == 1 && !next.Item(), "an item was added while unloading");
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
