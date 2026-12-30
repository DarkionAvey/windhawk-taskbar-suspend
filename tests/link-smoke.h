// The menu's process asking Explorer's, through the real message window.
#pragma once
#include <userenv.h>
#include "window-smoke.h"

namespace LinkSmoke {
using namespace ProcessSmoke;

// Explorer's side with the real work, and an event for its end.
struct Explorer {
    link::Server server;
    HANDLE done = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    std::atomic<int> runs = 0;
    Explorer() {
        Check(server.Start([this](const app::Plan& plan) {
            runs++;
            app::Run(plan);
            SetEvent(done);
        }), "server did not start");
    }
    ~Explorer() {
        server.Stop();
        CloseHandle(done);
    }
    void Finished() { Check(WaitForSingleObject(done, 60000) == WAIT_OBJECT_0, "the click did nothing"); }
    // How many clicks were taken. Stopping finishes them all first.
    int Clicks() {
        server.Stop();
        return runs;
    }
};

// "--menu-process <explorer pid>": the menu's side in another process.
inline int MenuProcess(DWORD explorer) {
    const HWND server = link::FindServer(explorer);
    if (!server) return 10;
    const link::Offer offer = link::Query(server);
    if (!offer) return 11;
    if (!link::Run(server, offer)) return 12;
    return static_cast<int>(offer.action);
}

// This user's token for an AppContainer, without installing one on the PC.
inline HANDLE AppContainerToken() {
    using CreateLowBoxToken = LONG(NTAPI*)(PHANDLE, HANDLE, ACCESS_MASK, void*, PSID, ULONG, PSID_AND_ATTRIBUTES, ULONG, PHANDLE);
    HANDLE token = nullptr, result = nullptr;
    PSID sid = nullptr;
    Check(OpenProcessToken(GetCurrentProcess(), TOKEN_ALL_ACCESS, &token) &&
          SUCCEEDED(DeriveAppContainerSidFromAppContainerName(L"taskbar-suspend-test", &sid)), "AppContainer SID");
    const auto create = reinterpret_cast<CreateLowBoxToken>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtCreateLowBoxToken"));
    const LONG status = create(&result, token, TOKEN_ALL_ACCESS, nullptr, sid, 0, nullptr, 0, nullptr);
    FreeSid(sid);
    CloseHandle(token);
    Check(status >= 0, "AppContainer token");
    return result;
}

inline int StartMenuProcess(const std::wstring& executable, bool appContainer) {
    std::wstring command = PrivateDesktop::Quote(executable) + L" --menu-process " + std::to_wstring(GetCurrentProcessId());
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION process{};
    HANDLE token = nullptr;
    if (appContainer) {
        // As installed apps are: readable by AppContainers.
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        Check(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;WD)(A;;GRGX;;;AC)", SDDL_REVISION_1, &descriptor, nullptr) &&
              SetFileSecurityW(executable.c_str(), DACL_SECURITY_INFORMATION, descriptor), "executable access");
        LocalFree(descriptor);
        token = AppContainerToken();
    }
    const BOOL created = CreateProcessAsUserW(token, executable.c_str(), command.data(), nullptr, nullptr, FALSE, CREATE_SUSPENDED,
                                              nullptr, nullptr, &startup, &process);
    const DWORD error = GetLastError();
    if (token) CloseHandle(token);
    Check(created != 0, "menu process did not start: " + std::to_string(error));
    DWORD isAppContainer = 0, length = 0, exitCode = 0;
    Check(OpenProcessToken(process.hProcess, TOKEN_QUERY, &token) &&
          GetTokenInformation(token, TokenIsAppContainer, &isAppContainer, sizeof(isAppContainer), &length), "menu process token");
    CloseHandle(token);
    ResumeThread(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    Check(!!isAppContainer == appContainer, "menu process has the wrong token");
    return static_cast<int>(exitCode);
}
}  // namespace LinkSmoke

static void MenuProcessSuspendsAndResumes(const std::wstring& fixture, bool appContainer) {
    using namespace LinkSmoke;
    Explorer explorer;
    App app(L"one");
    const std::wstring menu = CopyAs(fixture, L"menu.exe");
    for (const app::Action expected : {app::Action::Suspend, app::Action::Resume}) {
        Regression::Scope scope(expected == app::Action::Suspend ? "suspend" : "resume");
        explorer.server.SetTarget(app.windows);
        const int result = StartMenuProcess(menu, appContainer);
        Check(result == static_cast<int>(expected), "menu process result " + std::to_string(result));
        explorer.Finished();
        Check(expected == app::Action::Suspend ? Frozen(app.pid()) : Running(app.pid()), "wrong state after the click");
    }
}
static void TestLinkBetweenProcesses(const std::wstring& fixture) { MenuProcessSuspendsAndResumes(fixture, false); }
static void TestLinkFromAppContainer(const std::wstring& fixture) { MenuProcessSuspendsAndResumes(fixture, true); }

static void TestLinkTokens(const std::wstring&) {
    using namespace LinkSmoke;
    Explorer explorer;
    const HWND server = link::FindServer(GetCurrentProcessId());
    App first(L"one"), second(L"one");
    Check(!link::Query(server), "an item before any menu opened");
    explorer.server.SetTarget(first.windows);
    const link::Offer old = link::Query(server);
    Check(old && old.action == app::Action::Suspend, "no item for a running app");
    const link::Offer again = link::Query(server);
    Check(again.token == old.token && again.action == old.action, "one menu must keep one token");
    explorer.server.SetTarget(second.windows);
    link::Run(server, old);
    const link::Offer current = link::Query(server);
    Check(current.token != old.token, "two menus share a token");
    link::Run(server, old);
    Check(link::Query(server).token == current.token && link::Query(server), "a click on a closed menu was taken by the open one");
    link::Run(server, {current.token, app::Action::Resume});
    Check(bool(link::Query(server)), "a click for another action was taken");
    link::Run(server, current);
    explorer.Finished();
    Check(Running(first.pid()) && Frozen(second.pid()), "the click reached the wrong app");
    link::Run(server, current);
    explorer.server.SetTarget({});
    Check(!link::Query(server), "a pinned app that is not running has an item");
    Check(explorer.Clicks() == 1 && Frozen(second.pid()), "one menu took two clicks");
}

static void TestLinkEncoding(const std::wstring&) {
    for (unsigned token : {1u, 2u, 0x1FFFFFFFu}) {
        for (app::Action action : {app::Action::Suspend, app::Action::Resume}) {
            const link::Offer offer = link::Decode(link::Encode({token, action}));
            Check(offer.token == token && offer.action == action, "offer changed on the way");
        }
    }
    Check(!link::Encode({0, app::Action::Suspend}) && !link::Encode({1, app::Action::None}), "an empty offer must be zero");
    Check(!link::Decode(0) && !link::Decode(3) && !link::Decode(4 | 3) && !link::Decode(1), "invalid values must be refused");
}

// Without Explorer's side (mod off, Explorer restarting) there is no item.
static void TestLinkWithoutExplorer(const std::wstring&) {
    using namespace LinkSmoke;
    HWND closed = nullptr;
    App app(L"one");
    {
        Explorer explorer;
        closed = link::FindServer(GetCurrentProcessId());
        Check(closed != nullptr, "server not found");
        Check(!link::FindServer(app.pid()), "found another process's server");
        explorer.server.SetTarget(app.windows);
    }
    Check(!link::FindServer(GetCurrentProcessId()) && !link::Query(closed) && !link::Query(nullptr), "an item without Explorer");
    Check(!link::Run(closed, {1, app::Action::Suspend}) && Running(app.pid()), "a click without Explorer");
    Explorer restarted;
    Check(link::FindServer(GetCurrentProcessId()) != nullptr, "the server cannot start again");
}

static void TestLinkStopFinishesWork(const std::wstring&) {
    using namespace LinkSmoke;
    App app(L"one");
    HANDLE entered = CreateEventW(nullptr, TRUE, FALSE, nullptr), gate = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    link::Server server;
    std::atomic<int> finished = 0;
    Check(server.Start([&](const app::Plan& plan) {
        SetEvent(entered);
        WaitForSingleObject(gate, INFINITE);
        app::Run(plan);
        finished++;
    }), "server did not start");
    server.SetTarget(app.windows);
    const HWND window = link::FindServer(GetCurrentProcessId());
    link::Run(window, link::Query(window));
    WaitForSingleObject(entered, INFINITE);
    // The menu still gets its answers while an app is being suspended.
    server.SetTarget(app.windows);
    Check(link::Query(window).action == app::Action::Suspend, "the menu waits for running work");
    std::thread stop([&] { server.Stop(); });
    SetEvent(gate);
    stop.join();
    Check(finished == 1 && Frozen(app.pid()), "stopping cut the work short");
    server.Stop();
    CloseHandle(entered);
    CloseHandle(gate);
}
