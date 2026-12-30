// The taskbar half, against stand-ins for taskbar.dll's objects.
#pragma once
#include "menu-smoke.h"

namespace TaskbarSmoke {
struct Item {
    void* vtable;
    HWND hwnd;
};
struct Group {
    std::vector<Item*> items;
};
inline int g_windowItems, g_storeItems;
inline unsigned g_calls;
inline void Install() {
    taskbar::g_windowTaskItemVtable = &g_windowItems;
    taskbar::GetNumItems = [](void* group) { return int(static_cast<Group*>(group)->items.size()); };
    taskbar::GetTaskItem = [](void* group, int index) -> void* { return static_cast<Group*>(group)->items[size_t(index)]; };
    taskbar::GetWindow = [](void* item) {
        Check(static_cast<Item*>(item)->vtable == &g_windowItems, "a Store app was treated as a window");
        return static_cast<Item*>(item)->hwnd;
    };
    taskbar::GetJumpViewParams_Original = [](void*, void*, void*, int index, bool flag, void** params) -> HRESULT {
        g_calls++;
        Check(index == 7 && flag, "arguments changed");
        *params = &g_calls;
        return S_FALSE;
    };
}
}  // namespace TaskbarSmoke

static void TestTaskbarButtons(const std::wstring&) {
    using namespace TaskbarSmoke;
    Install();
    const auto window = [](ULONG_PTR value) { return reinterpret_cast<HWND>(value); };
    Item first{&g_windowItems, window(1)}, second{&g_windowItems, window(2)}, store{&g_storeItems, window(3)}, closed{&g_windowItems, nullptr};
    Group group{{&first, &store, nullptr, &closed, &second}};
    using Windows = std::vector<HWND>;
    Check(taskbar::ButtonWindows(&group, &second) == Windows{window(2)}, "one window of a group");
    Check(taskbar::ButtonWindows(&group, nullptr) == Windows{window(1), window(2)}, "all windows of a group");
    Check(taskbar::ButtonWindows(&group, &store).empty(), "a Store app");
    Group pinned;
    Check(taskbar::ButtonWindows(&pinned, nullptr).empty() && taskbar::ButtonWindows(nullptr, nullptr).empty(), "a pinned app");
}

// From the click on the button to the suspended app, both halves together.
static void TestTaskbarToMenu(const std::wstring&) {
    using namespace MenuSmoke;
    TaskbarSmoke::Install();
    Taskbar window;
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    taskbar::g_server.emplace();
    Check(taskbar::g_server->Start([done](const app::Plan& plan) {
        app::Run(plan);
        SetEvent(done);
    }), "server did not start");
    App app(L"one"), other(L"one");
    TaskbarSmoke::Item item{&TaskbarSmoke::g_windowItems, app.window()}, otherItem{&TaskbarSmoke::g_windowItems, other.window()};
    TaskbarSmoke::Group group{{&item, &otherItem}};
    void* params = nullptr;
    for (int round = 0; round < 3; round++) {
        Regression::Scope scope("round " + std::to_string(round));
        const bool suspend = round % 2 == 0;
        Check(taskbar::GetJumpViewParams_Hook(nullptr, &group, &item, 7, true, &params) == S_FALSE && params, "Windows' result changed");
        Menu menu;
        menu.Open();
        Check(menu.Text() == (suspend ? SuspendText() : ResumeText()), "wrong text");
        menu.Settle();
        menu.Press();
        Check(WaitForSingleObject(done, 60000) == WAIT_OBJECT_0, "the click did nothing");
        Check((suspend ? Frozen(app.pid()) : Running(app.pid())) && Running(other.pid()), "wrong app or state");
    }
    taskbar::g_server->Stop();
    CloseHandle(done);
}

// What turning the mod off does. Nothing but the windows says which apps are
// the mod's own, as after a restart of Explorer.
static void TestResumeOwnApps(const std::wstring&) {
    using namespace ProcessSmoke;
    MenuSmoke::Taskbar taskbar;  // Only its process resumes apps.
    App own(L"tree:" + Self()), two(L"two-threads"), foreign(L"one"), resumed(L"one"), running(L"one"), locked(L"locked");
    const auto marked = [](const App& app) {
        for (HWND hwnd : app.windows) if (GetPropW(hwnd, app::kSuspendedByMod)) return true;
        return false;
    };
    for (const App* app : {&own, &two, &resumed}) app::Run(PlanFor(app->windows, app::Action::Suspend));
    Check(process::Suspend(Identity(foreign.pid())) && process::Resume(Identity(resumed.pid())), "another program's part");
    Check(marked(own) && marked(two) && marked(resumed) && !marked(foreign) && !marked(running), "wrong marks");
    // An app that cannot be opened any more.
    Check(SetPropW(locked.window(), app::kSuspendedByMod, HANDLE(1)) != 0, "mark");
    // Kept suspended by the user's choice: only what is still suspended keeps its mark.
    app::g_resumeOnUnload = false;
    app::ReleaseOwn();
    Check(marked(own) && marked(two) && Frozen(own.pid()) && Frozen(two.pid()), "an app that stays suspended lost its mark or was resumed");
    Check(!marked(resumed), "a running app keeps a mark");
    Check(SetPropW(resumed.window(), app::kSuspendedByMod, HANDLE(1)) != 0, "mark");
    app::g_resumeOnUnload = true;
    app::ReleaseOwn();
    for (DWORD pid : own.pids) Check(Running(pid), "the app or its child is still suspended");
    Check(Running(two.pid()), "an app with two windows is still suspended");
    Check(Frozen(foreign.pid()), "resumed an app that another program suspended");
    Check(Running(resumed.pid()) && Running(running.pid()), "a running app changed");
    for (const App* app : {&own, &two, &resumed, &locked}) Check(!marked(*app), "a mark is left behind");
    Settle(own.window());
    Check(!IsIconic(own.window()), "the window was not restored");
    app::Run(PlanFor(own.windows, app::Action::Suspend));
    app::Run(PlanFor(own.windows, app::Action::Resume));
    Check(!marked(own), "resuming from the menu left the mark");
}

static void TestHosts(const std::wstring&) {
    Check(HostOf(L"C:\\Windows\\explorer.exe") == Host::Explorer && HostOf(L"C:\\WINDOWS\\Explorer.EXE") == Host::Explorer, "Explorer");
    Check(HostOf(L"C:\\Windows\\SystemApps\\ShellExperienceHost_cw5n1h2txyewy\\ShellExperienceHost.exe") == Host::Menu, "menu host");
    Check(HostOf(L"C:\\explorer.exe\\other.exe") == Host::Other && HostOf(L"") == Host::Other, "other programs");
}

static void TestSettings(const std::wstring&) {
    for (int value : {0, 1, 0}) {
        g_testMinimizeWindows = value;
        g_testResumeOnUnload = !value;
        g_host = Host::Explorer;
        Wh_ModSettingsChanged();
        Check(app::g_minimizeWindows == (value != 0) && app::g_resumeOnUnload == (value == 0), "a setting is not used");
    }
}
