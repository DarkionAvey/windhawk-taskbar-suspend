// Suspending and resuming real processes: what Nyrna's own tests do not cover
// (it has none for Windows) and where the port differs on purpose.
#pragma once
#include "app-fixture.h"

namespace ProcessSmoke {
using namespace AppFixture;

inline process::Id Identity(DWORD pid) {
    const auto id = process::Identify(pid);
    Check(id.has_value(), "app process has no identity");
    return *id;
}
inline bool ReadsSuspended(const App& app) {
    const auto processes = process::SystemProcesses();
    Check(processes.has_value(), "process list");
    return app::IsSuspended(*processes, app.pid(), app.windows);
}
}  // namespace ProcessSmoke

static void TestProcessTree(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"tree:" + Self());
    Check(app.pids.size() == 3, "app, child and grandchild");
    Check(process::Suspend(Identity(app.pid())), "suspend failed");
    for (DWORD pid : app.pids) Check(Frozen(pid), "a process of the tree still runs");
    Check(process::Resume(Identity(app.pid())), "resume failed");
    for (DWORD pid : app.pids) Check(Running(pid), "a process of the tree is still suspended");
}

// A protected program that an app started keeps running, with its children.
static void TestProtectedChild(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"tree:" + Self());
    g_newName = L"Rainmeter.exe";
    g_renamedPid = app.pids[1];
    Check(process::Suspend(Identity(app.pid())), "suspend failed");
    Check(Frozen(app.pids[0]), "the app itself still runs");
    Check(Running(app.pids[1]) && Running(app.pids[2]), "a protected child or its child was suspended");
    Check(process::Resume(Identity(app.pid())), "resume failed");
    for (DWORD pid : app.pids) Check(Running(pid), "left suspended");
}

static void TestProtectedNames(const std::wstring&) {
    using namespace process;
    for (const auto name : kNyrnaFilteredWindows) Check(IsProtectedName(name), "Nyrna's filter list");
    Check(IsProtectedName(L"EXPLORER.EXE") && IsProtectedName(L"shellexperiencehost.exe"), "names ignore case");
    Check(!IsProtectedName(L"") && !IsProtectedName(L"firefox.exe") && !IsProtectedName(L"explorer.exe.exe") && !IsProtectedName(L"explorer"),
          "only whole names match");
    Check(IsProtected(0) && IsProtected(4) && IsProtected(GetCurrentProcessId()), "idle, System and the mod's own process");
}

// Windows critical processes end in a blue screen when they stop.
static void TestCriticalProcesses(const std::wstring&) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W entry{sizeof(entry)};
    unsigned checked = 0;
    for (BOOL found = Process32FirstW(snapshot, &entry); found; found = Process32NextW(snapshot, &entry)) {
        for (const wchar_t* name : {L"csrss.exe", L"smss.exe", L"wininit.exe", L"services.exe", L"lsass.exe", L"winlogon.exe"}) {
            if (_wcsicmp(entry.szExeFile, name)) continue;
            Check(process::IsProtected(entry.th32ProcessID), "critical process is not protected: " + Regression::Narrow(name));
            checked++;
        }
    }
    CloseHandle(snapshot);
    Check(checked >= 5, "Windows' critical processes were not found");
}

// A process ID that Windows gave to another process since.
static void TestReusedProcessId(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"tree:" + Self());
    process::Id before = Identity(app.pid());
    Check(process::Children(before).size() == 1, "the app's child");
    before.created--;
    Check(!process::Suspend(before) && !process::Resume(before), "acted on another process with the same ID");
    for (DWORD pid : app.pids) Check(Running(pid), "another process was suspended");
    process::Id younger = Identity(app.pid());
    younger.created = Identity(app.pids[1]).created + 1;
    Check(process::Children(younger).empty(), "a process older than its parent is not its child");
}

static void TestExitedProcess(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    const process::Id id = Identity(app.pid());
    app.Exit();
    Check(!process::Suspend(id) && !process::Resume(id), "acted on an exited process");
    Check(app::MakePlan(app.windows).action == app::Action::None, "an exited app has an item");
}

// Nyrna takes any suspended thread for a suspended app.
static void TestOwnSuspendedThread(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"own-suspended");
    Check(!ReadsSuspended(app), "an app with a suspended thread of its own reads as suspended");
    Check(process::Suspend(Identity(app.pid())), "suspend failed");
    Check(ReadsSuspended(app), "suspended app reads as running");
    Check(process::Resume(Identity(app.pid())), "resume failed");
    Check(!ReadsSuspended(app), "resumed app reads as suspended");
    unsigned suspended = 0;
    for (DWORD count : SuspendCounts(app.pid())) suspended += count;
    Check(suspended == 1, "the app's own suspended thread was not left as it was");
}

// Other programs can start a thread in a suspended app, which then runs.
static void TestForeignThread(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"one");
    Check(process::Suspend(Identity(app.pid())), "suspend failed");
    HANDLE target = OpenProcess(PROCESS_ALL_ACCESS, FALSE, app.pid());
    const auto sleep = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "Sleep"));
    HANDLE thread = CreateRemoteThread(target, nullptr, 0, sleep, reinterpret_cast<void*>(ULONG_PTR(INFINITE)), 0, nullptr);
    Check(thread != nullptr, "remote thread");
    Check(!Frozen(app.pid()), "the new thread is running");
    Check(ReadsSuspended(app), "a new thread made the app read as running");
    CloseHandle(thread);
    CloseHandle(target);
}

static void TestWindowsOnTwoThreads(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"two-threads");
    const DWORD first = GetWindowThreadProcessId(app.windows[0], nullptr);
    Check(app.windows.size() == 2 && first != GetWindowThreadProcessId(app.windows[1], nullptr), "windows on two threads");
    HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, first);
    SuspendThread(thread);
    Check(!ReadsSuspended(app), "one of two window threads still runs");
    ResumeThread(thread);
    CloseHandle(thread);
    Check(process::Suspend(Identity(app.pid())) && ReadsSuspended(app), "suspended app reads as running");
}

// An app that cannot be opened (one that runs as administrator) has no item.
static void TestInaccessibleApp(const std::wstring&) {
    using namespace ProcessSmoke;
    App app(L"locked");
    Check(!OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, app.pid()), "the app can be opened");
    Check(app::MakePlan(app.windows).action == app::Action::None, "an app that cannot be suspended has an item");
}
