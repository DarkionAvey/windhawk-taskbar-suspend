// Minimizing before, and restoring after.
#pragma once
#include "process-smoke.h"

static app::Plan PlanFor(const std::vector<HWND>& windows, app::Action expected) {
    app::Plan plan = app::MakePlan(windows);
    Check(plan.action == expected, "the menu item offers the wrong action");
    return plan;
}

static void TestMaximizedWindow(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"maximized");
    Check(IsZoomed(app.window()), "maximized app");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(IsIconic(app.window()) && Frozen(app.pid()), "not minimized and suspended");
    app::Run(PlanFor(app.windows, app::Action::Resume));
    Settle(app.window());
    Check(IsZoomed(app.window()), "the window is no longer maximized");
}

// Without minimizing, resuming must not touch the window either.
static void TestVisibleWindowStaysPut(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"maximized");
    app::g_minimizeWindows = false;
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(IsZoomed(app.window()) && Frozen(app.pid()), "window changed without the setting");
    app::g_minimizeWindows = true;  // Changed while the app is suspended.
    app::Run(PlanFor(app.windows, app::Action::Resume));
    Settle(app.window());
    Check(IsZoomed(app.window()) && Running(app.pid()), "restoring took the window out of its maximized state");
}

static void TestTwoWindowsOneApp(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"two");
    const app::Plan plan = PlanFor(app.windows, app::Action::Suspend);
    Check(plan.processes.size() == 1 && plan.windows.size() == 2, "one app with two windows");
    app::Run(plan);
    Check(Frozen(app.pid()), "an app with two windows must be suspended once");
    for (HWND hwnd : app.windows) Check(IsIconic(hwnd), "a window was not minimized");
    app::Run(PlanFor(app.windows, app::Action::Resume));
    for (HWND hwnd : app.windows) {
        Settle(hwnd);
        Check(!IsIconic(hwnd), "a window was not restored");
    }
}

// An app that refuses to be minimized is suspended all the same.
static void TestStubbornWindow(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"stubborn");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(!IsIconic(app.window()) && Frozen(app.pid()), "not suspended");
    app::Run(PlanFor(app.windows, app::Action::Resume));
    Check(Running(app.pid()), "not resumed");
}

// Windows only hides the window of a hung app when it is told to minimize it.
static void TestHungWindow(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"hung");
    // Windows itself decides when an app counts as hung.
    DWORD_PTR ignored = 0;
    while (!IsHungAppWindow(app.window())) SendMessageTimeoutW(app.window(), WM_NULL, 0, 0, SMTO_NORMAL, 1000, &ignored);
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(IsWindowVisible(app.window()) && Frozen(app.pid()), "a hung app was not suspended, or its window is lost");
    app::Run(PlanFor(app.windows, app::Action::Resume));
    Check(IsWindowVisible(app.window()) && Running(app.pid()), "a hung app was not resumed");
}

// Windows makes the stand-in of a hung window only on the user's desktop, so the
// lookup is substituted. The stand-in here is a real window whose process cannot
// be opened, like that of dwm.exe.
static HWND g_standIn, g_behindStandIn;
static HWND WINAPI BehindStandIn(HWND hwnd) { return hwnd == g_standIn ? g_behindStandIn : nullptr; }
static void TestNotRespondingStandIn(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one"), other(L"locked");
    Check(window::g_hungWindowFromGhostWindow != nullptr, "this Windows has no lookup for stand-in windows");
    Check(window::Real(app.window()) == app.window(), "an ordinary window was replaced");
    g_standIn = other.window();
    g_behindStandIn = app.window();
    Check(app::MakePlan({g_standIn}).action == app::Action::None, "the stand-in's own process can be opened");
    window::g_hungWindowFromGhostWindow = BehindStandIn;
    app::Run(PlanFor({g_standIn}, app::Action::Suspend));
    Check(Frozen(app.pid()), "the app behind the stand-in was not suspended");
    app::Run(PlanFor({g_standIn}, app::Action::Resume));
    Check(Running(app.pid()), "the app behind the stand-in was not resumed");
    Settle(app.window());
    Check(!IsIconic(app.window()), "the window behind the stand-in was not restored");
}

// A resumed window can end up where Windows keeps minimized ones. Requests that
// wait in the suspended app's queue put it there.
static void TestBackOnScreen(const std::wstring&) {
    using namespace ProcessSmoke;
    const auto same = [](const RECT& a, const RECT& b) { return EqualRect(&a, &b) != 0; };
    for (const wchar_t* kind : {L"one", L"maximized"}) {
        App app(kind);
        const HWND hwnd = app.window();
        const bool maximized = IsZoomed(hwnd);
        const RECT before = window::Placement(hwnd).rcNormalPosition;
        app::Run(PlanFor(app.windows, app::Action::Suspend));
        ShowWindowAsync(hwnd, SW_SHOWNORMAL);
        SetWindowPos(hwnd, nullptr, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
        if (maximized) ShowWindowAsync(hwnd, SW_SHOWMAXIMIZED);
        app::Run(PlanFor(app.windows, app::Action::Resume));
        Settle(hwnd);
        const WINDOWPLACEMENT after = window::Placement(hwnd);
        const auto text = [](const RECT& r) { return std::to_string(r.left) + "," + std::to_string(r.top) + "," + std::to_string(r.right) + "," + std::to_string(r.bottom); };
        Check(same(after.rcNormalPosition, before), std::string(maximized ? "maximized" : "normal") + " window is at " + text(after.rcNormalPosition) + " instead of " + text(before));
        Check(!IsIconic(hwnd) && (IsZoomed(hwnd) != 0) == maximized, "the window came back in another state");
    }
    // A place on the screen is the app's own business.
    App moved(L"one");
    app::Run(PlanFor(moved.windows, app::Action::Suspend));
    ShowWindowAsync(moved.window(), SW_RESTORE);
    SetWindowPos(moved.window(), nullptr, 60, 70, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    app::Run(PlanFor(moved.windows, app::Action::Resume));
    Settle(moved.window());
    RECT rect{};
    GetWindowRect(moved.window(), &rect);
    Check(rect.left == 60 && rect.top == 70, "a window that moved on the screen was moved back");
}

// An app that is too busy to minimize in time does so once it is resumed, and
// must still end up open.
static void TestBusyWindow(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"busy");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(!IsIconic(app.window()) && Frozen(app.pid()), "the busy app is not suspended before it minimized");
    app::Run(PlanFor(app.windows, app::Action::Resume));
    HANDLE idle = OpenEventW(EVENT_MODIFY_STATE, FALSE, BusyEvent(app.pid()).c_str());
    Check(idle && SetEvent(idle), "busy event");
    CloseHandle(idle);
    Settle(app.window());
    Check(!IsIconic(app.window()), "the resumed app is minimized");
}

static void TestClosedWindow(const std::wstring&) {
    Check(app::MakePlan({nullptr, reinterpret_cast<HWND>(0x7FFFFFF0)}).action == app::Action::None, "a closed window has an item");
    Check(app::MakePlan({}).action == app::Action::None, "a button without windows has an item");
    Check(!window::Minimize(nullptr), "a closed window was minimized");
    window::Restore(nullptr);
}
