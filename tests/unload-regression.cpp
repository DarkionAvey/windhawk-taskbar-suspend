// Loads and unloads the mod as a real DLL, in the order Windhawk does it:
// Wh_ModInit, calls through the hooks, Wh_ModBeforeUninit, hooks removed,
// Wh_ModUninit, FreeLibrary.
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdio>
#include <functional>
#include <optional>
#include <thread>
#include "app-fixture.h"
#include "menu-page.h"
#include "unload-interface.h"

using AppFixture::App;
using AppFixture::Frozen;
using AppFixture::Running;

static std::wstring g_modPath;
static ModHooks g_hooks{};  // Zeroed when Windhawk has removed the hooks.
static std::function<void()> g_insideWindows = [] {};

namespace Windows {
static int g_windowItem;
struct Item {
    void* vtable = &g_windowItem;
    HWND hwnd;
};
static const WindowsFunctions kFunctions{
    [](void*, void*, void*, int, bool, void**) -> HRESULT { g_insideWindows(); return S_OK; },
    [](void*) { return 0; },
    [](void*, int) -> void* { return nullptr; },
    [](void* item) { return static_cast<Item*>(item)->hwnd; },
    &g_windowItem,
    [](void* frame, void*, void*) { g_insideWindows(); if (frame) MenuPage::Page::Of(frame).Fill(); },
    [](void* frame, bool) { MenuPage::Page::Of(frame).dismissed++; g_insideWindows(); },
    [](void* frame) { MenuPage::Page::Of(frame).Measure(); },
};
static void OpenMenu(MenuPage::Page& menu) {
    (g_hooks.contentsChanged ? g_hooks.contentsChanged : kFunctions.contentsChanged)(menu.Frame(), nullptr, nullptr);
}
}  // namespace Windows

enum class In { Explorer, Menu };
class Mod {
public:
    explicit Mod(In host, bool symbolsFound = true, bool resumeOnUnload = true) : m_module(LoadLibraryW(g_modPath.c_str())) {
        Check(m_module != nullptr, "mod DLL did not load");
        const Configuration configuration{host == In::Explorer ? L"C:\\Windows\\explorer.exe" : L"C:\\Windows\\ShellExperienceHost.exe",
                                          symbolsFound, Windows::kFunctions, resumeOnUnload};
        initialized = Export<BOOL(const Configuration*)>("Init")(&configuration);
        if (initialized) Export<void(ModHooks*)>("Hooks")(&g_hooks);
    }
    ~Mod() { Unload(); }
    static BOOL CALLBACK NoMark(HWND hwnd, LPARAM) { return !GetPropW(hwnd, L"WindhawkTaskbarSuspend.Suspended"); }
    void Before() { Export<void()>("Before")(); }
    void Unhook() { g_hooks = {}; }
    void Uninit() { Export<void()>("Uninit")(); }
    void Free() {
        Check(FreeLibrary(std::exchange(m_module, nullptr)) != 0, "FreeLibrary");
        Check(!GetModuleHandleW(L"unload-mod.dll"), "the mod DLL is still loaded");
    }
    void Unload() {
        if (!m_module) return;
        if (initialized) {
            Before();
            Unhook();
            Uninit();
        }
        Free();
    }
    BOOL initialized = FALSE;

private:
    template <typename T> T* Export(const char* name) { return reinterpret_cast<T*>(GetProcAddress(m_module, name)); }
    HMODULE m_module;
};

// The menu's side of the link, written out: what a menu that outlives the mod
// could still send.
static HWND Server() { return FindWindowExW(HWND_MESSAGE, nullptr, L"WindhawkTaskbarSuspend", nullptr); }
static LRESULT Ask() { return SendMessageW(Server(), RegisterWindowMessageW(L"WindhawkTaskbarSuspend.Query"), 0, 0); }
static void Click(LRESULT offer) { SendMessageW(Server(), RegisterWindowMessageW(L"WindhawkTaskbarSuspend.Run"), WPARAM(offer), 0); }
static void RightClick(HWND hwnd) {
    Windows::Item item{.hwnd = hwnd};
    void* params = nullptr;
    g_hooks.getJumpViewParams(nullptr, nullptr, &item, 0, false, &params);
}

static void SuspendAsAnotherProgram(const App& app) {
    using Suspend = LONG(NTAPI*)(HANDLE);
    const auto suspend = reinterpret_cast<Suspend>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtSuspendProcess"));
    Check(suspend(app.handle()) >= 0, "NtSuspendProcess");
}

// Without the mod the user could not resume an app that it suspended.
static void UnloadResumesOwnApps() {
    App app(L"one"), foreign(L"one");
    SuspendAsAnotherProgram(foreign);
    Mod mod(In::Explorer);
    RightClick(app.window());
    const LRESULT offer = Ask();
    Check((offer & 3) == 1, "a running app must offer Suspend");
    Click(offer);
    RightClick(app.window());
    // The mod says itself when the click is done; its longest wait is two times 500 ms.
    const ULONGLONG limit = GetTickCount64() + 5000;
    while ((Ask() & 3) != 2 && GetTickCount64() < limit) RightClick(app.window());
    Check(Frozen(app.pid()), "the app was not suspended");
    Check(!EnumWindows(Mod::NoMark, 0), "the suspended app has no mark");
    mod.Unload();
    Check(Running(app.pid()), "turning the mod off left the app suspended");
    AppFixture::Settle(app.window());
    Check(!IsIconic(app.window()), "turning the mod off left the window minimized");
    Check(EnumWindows(Mod::NoMark, 0) != 0, "turning the mod off left a mark on a window");
    Check(Frozen(foreign.pid()), "turning the mod off resumed an app that another program suspended");
}

// An update with the setting off: the app sleeps through it, and the new
// version can resume it.
static void UpdateKeepsAppsSuspended() {
    App app(L"one");
    {
        Mod mod(In::Explorer, true, false);
        RightClick(app.window());
        Click(Ask());
        mod.Unload();  // Finishes the click.
    }
    Check(Frozen(app.pid()) && IsIconic(app.window()), "the app did not stay suspended and minimized");
    Mod mod(In::Explorer, true, false);
    RightClick(app.window());
    const LRESULT offer = Ask();
    Check((offer & 3) == 2, "the new version does not offer Resume");
    Click(offer);
    mod.Unload();
    Check(Running(app.pid()), "the new version did not resume the app");
}

// Turned off with the setting off, then on and off again with it on: the app
// is still the mod's own.
static void SettingTurnedOnLater() {
    App app(L"one"), foreign(L"one");
    SuspendAsAnotherProgram(foreign);
    {
        Mod mod(In::Explorer, true, false);
        RightClick(app.window());
        Click(Ask());
        mod.Unload();
    }
    Check(Frozen(app.pid()), "the app did not stay suspended");
    { Mod mod(In::Explorer, true, false); }
    Check(Frozen(app.pid()), "the app did not stay suspended the second time");
    { Mod mod(In::Explorer, true, true); }
    Check(Running(app.pid()), "the mod forgot that it suspended the app");
    Check(Frozen(foreign.pid()), "resumed an app that another program suspended");
    Check(EnumWindows(Mod::NoMark, 0) != 0, "a mark is left on a window");
}

// Every property of the mod on any window, whatever it is called after the prefix.
using ModProperty = std::pair<HWND, std::wstring>;
static std::vector<ModProperty> ModProperties() {
    std::vector<ModProperty> found;
    EnumWindows([](HWND hwnd, LPARAM result) -> BOOL {
        EnumPropsExW(hwnd, [](HWND hwnd, LPWSTR name, HANDLE, ULONG_PTR result) -> BOOL {
            if (!IS_INTRESOURCE(name) && wcsstr(name, L"Windhawk")) reinterpret_cast<std::vector<ModProperty>*>(result)->emplace_back(hwnd, name);
            return TRUE;
        }, result);
        return TRUE;
    }, reinterpret_cast<LPARAM>(&found));
    std::ranges::sort(found);
    return found;
}
static void ResumeAsAnotherProgram(const App& app) {
    using Resume = LONG(NTAPI*)(HANDLE);
    Check(reinterpret_cast<Resume>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtResumeProcess"))(app.handle()) >= 0, "NtResumeProcess");
}

// The only properties that may outlast the mod, and only on the windows of apps
// that the user keeps suspended. Add one here only if the next run of the mod
// needs it for such an app. Everything else must be gone, whatever the setting.
static const std::vector<std::wstring> kKeptWithSuspendedApps{L"WindhawkTaskbarSuspend.Suspended"};

static void MarksAfterUnload() {
    for (bool resumeOnUnload : {true, false}) {
        const std::string when = resumeOnUnload ? "resumeOnUnload on: " : "resumeOnUnload off: ";
        App first(L"one"), second(L"maximized"), resumedElsewhere(L"one"), untouched(L"one"), foreign(L"one");
        SuspendAsAnotherProgram(foreign);
        Check(ModProperties().empty(), when + "marks before the mod ran");
        Mod mod(In::Explorer, true, resumeOnUnload);
        for (const App* app : {&first, &second, &resumedElsewhere}) {
            RightClick(app->window());
            Click(Ask());
        }
        // The clicks are done in order; the mod's answer says when the last one is.
        const ULONGLONG limit = GetTickCount64() + 5000;
        do RightClick(resumedElsewhere.window());
        while ((Ask() & 3) != 2 && GetTickCount64() < limit);
        ResumeAsAnotherProgram(resumedElsewhere);
        mod.Unload();
        std::vector<ModProperty> expected;
        if (!resumeOnUnload) {
            for (const App* app : {&first, &second}) {
                for (const std::wstring& name : kKeptWithSuspendedApps) expected.emplace_back(app->window(), name);
            }
        }
        std::ranges::sort(expected);
        Check(ModProperties() == expected, when + "wrong properties are on windows after unloading");
        for (const App* app : {&first, &second}) Check(resumeOnUnload ? Running(app->pid()) : Frozen(app->pid()), when + "wrong state");
        Check(Running(resumedElsewhere.pid()) && Running(untouched.pid()) && Frozen(foreign.pid()), when + "another app changed");
    }
}

// A click just before the mod is turned off must not leave the app suspended.
static void ClickThenUnload() {
    App app(L"one");
    Mod mod(In::Explorer);
    RightClick(app.window());
    Click(Ask());
    mod.Unload();
    Check(Running(app.pid()), "the last click left the app suspended");
}

// The mod is turned off and on while an app is suspended.
static void ToggledModKnowsSuspendedApps() {
    App app(L"one");
    SuspendAsAnotherProgram(app);
    {
        Mod mod(In::Explorer);
        Check(mod.initialized, "the mod did not start");
    }
    Check(Frozen(app.pid()), "turning the mod off resumed the app");
    Check(!Server(), "the message window is still there");
    {
        Mod mod(In::Explorer);
        RightClick(app.window());
        const LRESULT offer = Ask();
        Check((offer & 3) == 2, "the reloaded mod does not offer Resume");
        Click(offer);
        mod.Unload();
    }
    Check(Running(app.pid()), "the reloaded mod did not resume the app");
    Mod mod(In::Explorer);
    RightClick(app.window());
    Check((Ask() & 3) == 1, "a resumed app must offer Suspend");
}

// A menu that was open across the reload must not act.
static void StaleMenuAfterReload() {
    App app(L"one");
    LRESULT stale = 0;
    {
        Mod mod(In::Explorer);
        RightClick(app.window());
        stale = Ask();
    }
    Sleep(50);  // Tokens start from the clock, which advances in steps.
    Mod mod(In::Explorer);
    RightClick(app.window());
    Check(Ask() != stale, "a reloaded mod reuses the tokens of the old one");
    Click(stale);
    mod.Unload();
    Check(Running(app.pid()), "a menu from before the reload suspended an app");
}

// Threads can still be inside Windows' function, and return into the mod.
static void WaitsForRunningHooks(const std::function<void()>& call) {
    HANDLE entered = CreateEventW(nullptr, TRUE, FALSE, nullptr), gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE uninitialized = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_insideWindows = [&] {
        SetEvent(entered);
        WaitForSingleObject(gate, INFINITE);
    };
    std::thread caller(call);
    WaitForSingleObject(entered, INFINITE);
    HMODULE module = GetModuleHandleW(L"unload-mod.dll");
    reinterpret_cast<void (*)()>(GetProcAddress(module, "Before"))();
    std::thread uninit([&] {
        reinterpret_cast<void (*)()>(GetProcAddress(module, "Uninit"))();
        SetEvent(uninitialized);
    });
    Check(WaitForSingleObject(uninitialized, 300) == WAIT_TIMEOUT, "the mod unloads while a thread is inside its hook");
    SetEvent(gate);
    caller.join();
    uninit.join();
    g_insideWindows = [] {};
    for (HANDLE handle : {entered, gate, uninitialized}) CloseHandle(handle);
}
static void WaitsInExplorer() {
    App app(L"one");
    Mod mod(In::Explorer);
    WaitsForRunningHooks([&] { RightClick(app.window()); });
    mod.initialized = FALSE;  // Uninitialized above.
    mod.Unhook();
    mod.Free();
}
static void WaitsInMenu() {
    Mod mod(In::Menu);
    WaitsForRunningHooks([] {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        g_hooks.contentsChanged(nullptr, nullptr, nullptr);
    });
    mod.initialized = FALSE;
    mod.Unhook();
    mod.Free();
}

// The taskbar and a stand-in for Explorer's answer, so that only one copy of the
// mod runs.
struct OfferingExplorer {
    HWND taskbar, server;
    WNDCLASSW serverClass{};
    OfferingExplorer() {
        WNDCLASSW windowClass{};
        windowClass.lpfnWndProc = DefWindowProcW;
        windowClass.lpszClassName = L"Shell_TrayWnd";
        windowClass.hInstance = GetModuleHandleW(nullptr);
        RegisterClassW(&windowClass);
        taskbar = CreateWindowExW(0, L"Shell_TrayWnd", nullptr, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, windowClass.hInstance, nullptr);
        serverClass.hInstance = windowClass.hInstance;
        serverClass.lpszClassName = L"WindhawkTaskbarSuspend";
        serverClass.lpfnWndProc = [](HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) -> LRESULT {
            return message == RegisterWindowMessageW(L"WindhawkTaskbarSuspend.Query") ? (5 << 2 | 1) : DefWindowProcW(hwnd, message, wParam, lParam);
        };
        RegisterClassW(&serverClass);
        server = CreateWindowExW(0, serverClass.lpszClassName, nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, serverClass.hInstance, nullptr);
    }
    ~OfferingExplorer() {
        DestroyWindow(server);
        DestroyWindow(taskbar);
        UnregisterClassW(serverClass.lpszClassName, serverClass.hInstance);
    }
    OfferingExplorer(const OfferingExplorer&) = delete;
};

// Closing the menu runs messages, and with them the unloading, while XAML is
// still calling the item's handler.
static void UnloadInsideClick() {
    OfferingExplorer explorer;
    MenuPage::Page menu;
    Mod mod(In::Menu);
    Windows::OpenMenu(menu);
    menu.Settle();
    static HANDLE unload;
    static bool removed, waited;
    g_insideWindows = [&] {
        unload = CreateThread(nullptr, 0, [](void* mod) -> DWORD { static_cast<Mod*>(mod)->Before(); return 0; }, &mod, 0, nullptr);
        MenuPage::PumpUntil([&] { return !menu.Item(); }, "the item was not removed");
        removed = true;
        waited = WaitForSingleObject(unload, 300) == WAIT_TIMEOUT;
    };
    menu.Press();
    g_insideWindows = [] {};
    while (MsgWaitForMultipleObjects(1, &unload, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0) MenuPage::Pump();
    CloseHandle(unload);
    Check(removed && waited, "the mod unloads while XAML is still calling its handler");
    mod.Unhook();
    mod.Uninit();
    mod.initialized = FALSE;
    mod.Free();
}

// Windows' list refuses a part of the removal. The mod must still go completely.
static void UnloadAfterFailedRemoval() {
    OfferingExplorer explorer;
    MenuPage::Page menu;
    Mod mod(In::Menu);
    Windows::OpenMenu(menu);
    menu.Settle();
    const auto footer = MenuPage::controls::ListViewBase::FooterProperty();
    bool failed = false;
    const auto token = menu.list.RegisterPropertyChangedCallback(footer, [&](const auto&, const auto&) {
        failed = true;
        throw winrt::hresult_error(E_FAIL);
    });
    HANDLE unload = CreateThread(nullptr, 0, [](void* mod) -> DWORD { static_cast<Mod*>(mod)->Before(); return 0; }, &mod, 0, nullptr);
    MenuPage::PumpUntil([&] { return WaitForSingleObject(unload, 0) == WAIT_OBJECT_0; }, "unloading does not finish");
    CloseHandle(unload);
    menu.list.UnregisterPropertyChangedCallback(footer, token);
    Check(failed, "the removal did not fail");
    mod.Unhook();
    mod.Uninit();
    mod.initialized = FALSE;
    mod.Free();  // Checks that the DLL is gone.
    menu.root.InvalidateMeasure();
    Windows::OpenMenu(menu);
    menu.Settle();
}

// An open menu keeps living after the mod in ShellExperienceHost is gone.
static void OpenMenuOutlivesMod() {
    OfferingExplorer explorer;
    std::optional<MenuPage::Page> page(std::in_place);
    MenuPage::Page& menu = *page;
    menu.Fill();
    menu.Settle();
    menu.Measure();
    const float height = menu.height;
    const winrt::weak_ref<MenuPage::xaml::FrameworkElement> root = menu.root;
    winrt::weak_ref<MenuPage::controls::Button> button;
    {
        Mod mod(In::Menu);
        Check(mod.initialized, "the mod did not start");
        Windows::OpenMenu(menu);
        menu.Settle();
        Check(menu.Item() && menu.height > height, "no item in the menu");
        button = menu.Item();
        HANDLE unload = CreateThread(nullptr, 0, [](void* mod) -> DWORD { static_cast<Mod*>(mod)->Before(); return 0; }, &mod, 0, nullptr);
        while (MsgWaitForMultipleObjects(1, &unload, FALSE, INFINITE, QS_ALLINPUT) != WAIT_OBJECT_0) {
            MenuPage::Pump();
        }
        CloseHandle(unload);
        mod.Unhook();
        mod.Uninit();
        mod.initialized = FALSE;
        mod.Free();
    }
    Check(!menu.list.Header() && !menu.list.Footer() && menu.Rows() == menu.rows, "the open menu kept the item");
    Check(menu.height == height, "turning the mod off left empty space in the open menu");
    for (uint32_t i = 0; i < menu.rows.size(); i++) {
        const auto margin = MenuPage::xaml::FrameworkElement::MarginProperty();
        const auto row = menu.list.ContainerFromIndex(i);
        Check(row.ReadLocalValue(margin) == MenuPage::xaml::DependencyProperty::UnsetValue(), "a row kept the margin of the mod");
    }
    MenuPage::PumpUntil([&] { return !button.get(); }, "the item is still alive after the mod");
    // Layout, a refill and closing run nothing of the mod, whose code is gone.
    menu.root.InvalidateMeasure();
    menu.Settle();
    Windows::OpenMenu(menu);
    menu.Settle();
    Check(!menu.Item(), "menu after the mod");
    page.reset();
    MenuPage::PumpUntil([&] { return !root.get(); }, "the mod left a reference to the menu");
}

// Unknown Windows version: Windhawk frees the DLL without Wh_ModUninit.
static void FailedStart() {
    for (In host : {In::Explorer, In::Menu}) {
        const wchar_t* module = host == In::Explorer ? L"taskbar.dll" : L"JumpViewUI.dll";
        {
            Mod mod(host, false);
            Check(!mod.initialized, "started without its symbols");
            Check(!Server(), "a mod that did not start left its window");
            Check(!GetModuleHandleW(module), "a mod that did not start keeps a Windows DLL loaded");
        }
        Mod mod(host);
        Check(mod.initialized && GetModuleHandleW(module), "the mod does not start on this Windows");
        mod.Unload();
        Check(!GetModuleHandleW(module), "the unloaded mod keeps a Windows DLL loaded");
    }
}

static DWORD ThreadCount() {
    DWORD count = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 entry{sizeof(entry)};
    for (BOOL found = Thread32First(snapshot, &entry); found; found = Thread32Next(snapshot, &entry)) {
        count += entry.th32OwnerProcessID == GetCurrentProcessId();
    }
    CloseHandle(snapshot);
    return count;
}
static void RepeatedToggles() {
    App app(L"one");
    const auto toggle = [&] {
        Mod mod(In::Explorer);
        Check(mod.initialized && Server(), "the mod did not start again");
        RightClick(app.window());
        Check((Ask() & 3) == 1, "no item after starting again");
    };
    for (int i = 0; i < 3; i++) toggle();  // Windows' own caches.
    DWORD before = 0, after = 0;
    const DWORD threads = ThreadCount();
    GetProcessHandleCount(GetCurrentProcess(), &before);
    for (int i = 0; i < 20; i++) toggle();
    GetProcessHandleCount(GetCurrentProcess(), &after);
    Check(after < before + 20, "handles leak: " + std::to_string(before) + " to " + std::to_string(after));
    Check(ThreadCount() <= threads, "threads outlive the mod");
}

int wmain(int argc, wchar_t** argv) {
    if (argc == 3 && !wcscmp(argv[1], L"--app")) return AppFixture::RunApp(argv[2]);
    if (argc == 2) return PrivateDesktop::Run(L"--on-private-desktop " + PrivateDesktop::Quote(argv[1]));
    if (argc != 3 || wcscmp(argv[1], L"--on-private-desktop")) return 2;
    g_modPath = argv[2];
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    // The mod resumes apps only in the process with the taskbar.
    WNDCLASSW taskbarClass{};
    taskbarClass.lpfnWndProc = DefWindowProcW;
    taskbarClass.lpszClassName = L"Shell_TrayWnd";
    taskbarClass.hInstance = GetModuleHandleW(nullptr);
    RegisterClassW(&taskbarClass);
    if (!CreateWindowExW(0, L"Shell_TrayWnd", nullptr, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, taskbarClass.hInstance, nullptr)) return 3;
    const struct {
        const char* name;
        void (*run)();
    } tests[] = {{"failed start", FailedStart},
                 {"unload resumes its own apps", UnloadResumesOwnApps},
                 {"update keeps apps suspended", UpdateKeepsAppsSuspended},
                 {"setting turned on later", SettingTurnedOnLater},
                 {"marks after unload", MarksAfterUnload},
                 {"click just before unload", ClickThenUnload},
                 {"reloaded mod knows suspended apps", ToggledModKnowsSuspendedApps},
                 {"stale menu after reload", StaleMenuAfterReload},
                 {"unload waits for hooks in Explorer", WaitsInExplorer},
                 {"unload waits for hooks in the menu", WaitsInMenu},
                 {"unload inside a click", UnloadInsideClick},
                 {"unload after a failed removal", UnloadAfterFailedRemoval},
                 {"open menu outlives the mod", OpenMenuOutlivesMod},
                 {"repeated toggles", RepeatedToggles}};
    for (const auto& test : tests) {
        try {
            test.run();
            printf("PASS: %s\n", test.name);
        } catch (const std::exception& error) {
            fprintf(stderr, "FAIL: %s: %s\n", test.name, error.what());
            fflush(nullptr);
            ExitProcess(1);
        }
        fflush(nullptr);
    }
    return 0;
}
