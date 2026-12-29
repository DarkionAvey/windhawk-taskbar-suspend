// Nyrna's own tests, ported: same situation and same outcome, but with real
// apps instead of mocks. docs/nyrna/porting.md maps each of them.
#pragma once
#include "window-smoke.h"

// active_window_test "suspends normal window"; apps_list "suspends correctly".
static void TestNyrnaSuspendsRunningApp(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(Frozen(app.pid()), "the app still runs, or was suspended twice");
    PlanFor(app.windows, app::Action::Resume);
}

// active_window_test "resumes suspended window"; apps_list "resumes correctly".
static void TestNyrnaResumesSuspendedApp(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    app::Run(PlanFor(app.windows, app::Action::Resume));
    Check(Running(app.pid()), "the app is still suspended");
    Settle(app.window());
    Check(!IsIconic(app.window()), "the window was not restored");
    PlanFor(app.windows, app::Action::Suspend);
}

// active_window_test "explorer.exe executable aborts on Win32".
static void TestNyrnaExplorerIsRefused(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    g_newName = L"explorer.exe";
    g_renamedPid = app.pid();
    Check(app::MakePlan(app.windows).action == app::Action::None, "Explorer has an item");
    Check(!process::Suspend(Identity(app.pid())) && Running(app.pid()), "Explorer was suspended");
}

// active_window_test "suspend failure returns false"; apps_list_cubit
// "adds InteractionError to window on failure" and _suspend's restore.
static void TestNyrnaSuspendFailure(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    process::Id stale = Identity(app.pid());
    stale.created--;
    Check(!app::Suspend(stale, app.windows), "a failed suspend reported success");
    Settle(app.window());
    Check(!IsIconic(app.window()), "the window looks suspended after a failure");
    Check(Running(app.pid()), "the app was suspended");
}

// active_window_test "failed resume returns false": nothing is restored.
static void TestNyrnaResumeFailure(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"minimized");
    process::Id stale = Identity(app.pid());
    stale.created--;
    Check(!app::Resume(stale, app.windows), "a failed resume reported success");
    Settle(app.window());
    Check(IsIconic(app.window()), "the window was restored after a failure");
}

// active_window_test "no flag or preference defaults to minimizing".
static void TestNyrnaMinimizesByDefault(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(IsIconic(app.window()), "the window was not minimized before suspending");
}

// active_window_test "no flag & preference=false does not minimize".
static void TestNyrnaPreferenceOff(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    app::g_minimizeWindows = false;
    app::Run(PlanFor(app.windows, app::Action::Suspend));
    Check(!IsIconic(app.window()) && Frozen(app.pid()), "minimized although turned off");
}

// apps_list_cubit_test "process changed externally updates state".
static void TestNyrnaExternalChange(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    PlanFor(app.windows, app::Action::Suspend);
    using Call = LONG(NTAPI*)(HANDLE);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    reinterpret_cast<Call>(GetProcAddress(ntdll, "NtSuspendProcess"))(app.handle());
    PlanFor(app.windows, app::Action::Resume);
    reinterpret_cast<Call>(GetProcAddress(ntdll, "NtResumeProcess"))(app.handle());
    PlanFor(app.windows, app::Action::Suspend);
}

// AppsListCubit.toggle reads the state again before it acts.
static void TestNyrnaRefreshesBeforeToggle(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    const app::Plan suspend = PlanFor(app.windows, app::Action::Suspend);
    app::Run(suspend);
    app::Run(suspend);
    Check(Frozen(app.pid()), "a stale click suspended the app twice");
    const app::Plan resume = PlanFor(app.windows, app::Action::Resume);
    app::Run(resume);
    Settle(app.window());
    ShowWindow(app.window(), SW_MINIMIZE);
    app::Run(resume);
    Check(IsIconic(app.window()) && Running(app.pid()), "a stale click touched a running app");
}

// apps_list_cubit_test, group toggleAll: three apps, two on the button.
static void TestNyrnaToggleAll(const std::wstring&) {
    using namespace ProcessSmoke;
    App other(L"one"), first(L"one"), second(L"one");
    const std::vector<HWND> button{first.window(), second.window()};
    {
        Regression::Scope scope("suspends multiple instances");
        app::Run(PlanFor(button, app::Action::Suspend));
        Check(Frozen(first.pid()) && Frozen(second.pid()) && Running(other.pid()), "wrong apps suspended");
    }
    {
        Regression::Scope scope("resumes multiple instances");
        app::Run(PlanFor(button, app::Action::Resume));
        Check(Running(first.pid()) && Running(second.pid()) && Running(other.pid()), "wrong apps resumed");
    }
    {
        Regression::Scope scope("only suspends if some are already suspended");
        app::Run(PlanFor({second.window()}, app::Action::Suspend));
        app::Run(PlanFor(button, app::Action::Suspend));
        Check(Frozen(first.pid()) && Frozen(second.pid()) && Running(other.pid()), "an already suspended app was changed");
    }
}

// process_test "status is normal"; linux_process_repository_test, groups
// getProcessStatus, exists, suspend and resume for an invalid pid.
static void TestNyrnaProcessStatus(const std::wstring&) {
    using namespace ProcessSmoke;
    const auto processes = process::SystemProcesses();
    Check(processes && !process::IsThreadSuspended(*processes, GetCurrentProcessId(), GetCurrentThreadId()), "this process reads as suspended");
    Check(!process::IsThreadSuspended(*processes, 0xFFFFFFF0, 1), "an unknown process reads as suspended");
    Check(!process::Identify(0xFFFFFFF0), "an unknown process exists");
    Check(!process::Suspend({0xFFFFFFF0, 1}) && !process::Resume({0xFFFFFFF0, 1}), "acted on an unknown process");
    Check(process::Identify(GetCurrentProcessId()).has_value(), "this process does not exist");
}
