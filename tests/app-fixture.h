// Real apps to suspend: this executable, started again with "--app <kind>".
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <aclapi.h>
#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "regression-registry.h"
#include "private-desktop.h"

namespace AppFixture {
// ---- The app's side. It reports on its standard output and ends with "ready".
inline void Say(const std::string& line) {
    DWORD written = 0;
    const std::string text = line + "\n";
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text.data(), DWORD(text.size()), &written, nullptr);
}

inline PROCESS_INFORMATION Launch(const std::wstring& executable, const std::wstring& arguments, HANDLE output) {
    std::wstring command = PrivateDesktop::Quote(executable) + L" " + arguments;
    STARTUPINFOW startup{sizeof(startup)};
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdOutput = output;
    startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION process{};
    Check(CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &startup, &process) != 0,
          "app did not start");
    return process;
}

inline std::wstring Self() {
    wchar_t path[MAX_PATH]{};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    return path;
}

inline LRESULT CALLBACK RefuseMinimize(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HCBT_MINMAX && LOWORD(lParam) == SW_MINIMIZE) return 1;
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Windows gives a thread its timers only when nothing else waits for it, so the
// answer to WM_APP says that everything sent before it is done.
inline std::wstring IdleEvent(HWND hwnd) {
    return L"Local\\taskbar-suspend-test-idle-" + std::to_wstring(reinterpret_cast<ULONG_PTR>(hwnd));
}
inline LRESULT CALLBACK AppWindow(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_APP) return SetTimer(hwnd, 1, USER_TIMER_MINIMUM, nullptr) ? 0 : 1;
    if (message == WM_TIMER) {
        KillTimer(hwnd, 1);
        HANDLE idle = OpenEventW(EVENT_MODIFY_STATE, FALSE, IdleEvent(hwnd).c_str());
        SetEvent(idle);
        CloseHandle(idle);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

inline HWND ShowAppWindow(int show = SW_SHOWNORMAL) {
    WNDCLASSW windowClass{};
    windowClass.lpfnWndProc = AppWindow;
    windowClass.hInstance = GetModuleHandleW(nullptr);
    windowClass.lpszClassName = L"TaskbarSuspendTestApp";
    RegisterClassW(&windowClass);
    HWND hwnd = CreateWindowExW(0, windowClass.lpszClassName, L"app", WS_OVERLAPPEDWINDOW, 10, 10, 300, 200, nullptr, nullptr,
                                windowClass.hInstance, nullptr);
    ShowWindow(hwnd, show);
    ShowWindow(hwnd, show);  // The first call may use the show state of the parent's STARTUPINFO.
    Say("window " + std::to_string(reinterpret_cast<ULONG_PTR>(hwnd)));
    return hwnd;
}

inline void Pump() {
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
}

inline std::wstring BusyEvent(DWORD pid) { return L"Local\\taskbar-suspend-test-busy-" + std::to_wstring(pid); }

inline DWORD WINAPI SleepForever(void*) {
    Sleep(INFINITE);
    return 0;
}
inline DWORD WINAPI SecondWindow(void* ready) {
    ShowAppWindow();
    SetEvent(ready);
    Pump();
    return 0;
}

// kind: one, two, maximized, minimized, hung, busy, stubborn, two-threads,
// own-suspended, locked, idle, or "tree:<executable>" (starts one idle child with a child).
inline int RunApp(const std::wstring& kind) {
    // Text input would start threads long after the window shows. Suspending a
    // process misses a thread that is being created, or suspends it twice.
    using DisableIme = BOOL(WINAPI*)(DWORD);
    reinterpret_cast<DisableIme>(GetProcAddress(LoadLibraryW(L"imm32.dll"), "ImmDisableIME"))(DWORD(-1));
    Say("pid " + std::to_string(GetCurrentProcessId()));
    if (kind.starts_with(L"tree:")) {
        ShowAppWindow();
        Launch(kind.substr(5), L"--app parent", GetStdHandle(STD_OUTPUT_HANDLE));
        Pump();  // The last descendant says "ready".
        return 0;
    }
    if (kind == L"parent") {
        Launch(Self(), L"--app idle", GetStdHandle(STD_OUTPUT_HANDLE));
        Sleep(INFINITE);
    }
    if (kind == L"idle") {
        Say("ready");
        Sleep(INFINITE);
    }
    if (kind == L"locked") {
        // What an app that runs as administrator looks like: it cannot be opened.
        ACL empty{};
        InitializeAcl(&empty, sizeof(empty), ACL_REVISION);
        SetSecurityInfo(GetCurrentProcess(), SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &empty, nullptr);
    }
    if (kind == L"own-suspended") CreateThread(nullptr, 0, SleepForever, nullptr, CREATE_SUSPENDED, nullptr);
    ShowAppWindow(kind == L"maximized" ? SW_SHOWMAXIMIZED : kind == L"minimized" ? SW_SHOWMINIMIZED : SW_SHOWNORMAL);
    if (kind == L"two") ShowAppWindow();
    if (kind == L"two-threads") {
        HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        CreateThread(nullptr, 0, SecondWindow, ready, 0, nullptr);
        WaitForSingleObject(ready, INFINITE);
    }
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
    if (kind == L"stubborn") SetWindowsHookExW(WH_CBT, RefuseMinimize, nullptr, GetCurrentThreadId());
    HANDLE busy = CreateEventW(nullptr, TRUE, FALSE, BusyEvent(GetCurrentProcessId()).c_str());
    Say("ready");
    if (kind == L"hung") Sleep(INFINITE);
    if (kind == L"busy") {
        // Busy until the test says otherwise.
        WaitForSingleObject(busy, INFINITE);
    }
    Pump();
    return 0;
}

// ---- The test's side.
class App {
public:
    explicit App(const std::wstring& kind, const std::wstring& executable = Self()) {
        HANDLE read = nullptr, write = nullptr;
        SECURITY_ATTRIBUTES inherit{sizeof(inherit), nullptr, TRUE};
        Check(CreatePipe(&read, &write, &inherit, 0) != 0, "app pipe");
        SetHandleInformation(read, HANDLE_FLAG_INHERIT, 0);
        m_process = Launch(executable, L"--app " + PrivateDesktop::Quote(kind), write);
        CloseHandle(write);
        std::string text;
        char buffer[256];
        DWORD count = 0;
        while (text.find("ready\n") == std::string::npos && ReadFile(read, buffer, sizeof(buffer), &count, nullptr) && count) {
            text.append(buffer, count);
        }
        CloseHandle(read);
        Check(text.find("ready\n") != std::string::npos, "app did not become ready: " + text);
        std::istringstream lines(text);
        for (std::string word; lines >> word;) {
            ULONG_PTR value = 0;
            if (word == "pid" && lines >> value) pids.push_back(DWORD(value));
            if (word == "window" && lines >> value) windows.push_back(reinterpret_cast<HWND>(value));
        }
    }
    ~App() {
        // Descendants too; TerminateProcess also ends a suspended process.
        for (DWORD pid : pids) {
            if (HANDLE process = OpenProcess(PROCESS_TERMINATE, FALSE, pid)) {
                TerminateProcess(process, 0);
                CloseHandle(process);
            }
        }
        Exit();
        CloseHandle(m_process.hThread);
        CloseHandle(m_process.hProcess);
    }
    App(const App&) = delete;
    App& operator=(const App&) = delete;
    void Exit() {
        TerminateProcess(m_process.hProcess, 0);
        WaitForSingleObject(m_process.hProcess, INFINITE);
    }
    HANDLE handle() const { return m_process.hProcess; }
    DWORD pid() const { return pids.front(); }
    HWND window() const { return windows.front(); }

    std::vector<DWORD> pids;  // The app, its child, its grandchild.
    std::vector<HWND> windows;

private:
    PROCESS_INFORMATION m_process{};
};

// How often each thread of a process is suspended, from the call that Windows
// itself counts with: independent of how the mod reads the state.
inline std::vector<DWORD> SuspendCounts(DWORD pid) {
    std::vector<DWORD> counts;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    THREADENTRY32 entry{sizeof(entry)};
    for (BOOL found = Thread32First(snapshot, &entry); found; found = Thread32Next(snapshot, &entry)) {
        if (entry.th32OwnerProcessID != pid) continue;
        if (HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID)) {
            const DWORD previous = SuspendThread(thread);
            if (previous != DWORD(-1)) {
                ResumeThread(thread);
                counts.push_back(previous);
            }
            CloseHandle(thread);
        }
    }
    CloseHandle(snapshot);
    Check(!counts.empty(), "no threads to inspect");
    return counts;
}
inline bool AllThreads(DWORD pid, DWORD count) {
    for (DWORD actual : SuspendCounts(pid)) if (actual != count) return false;
    return true;
}
inline bool Frozen(DWORD pid) { return AllThreads(pid, 1); }
inline bool Running(DWORD pid) { return AllThreads(pid, 0); }

// The window's thread has handled everything asked of it before this.
inline void Settle(HWND hwnd) {
    HANDLE idle = CreateEventW(nullptr, TRUE, FALSE, IdleEvent(hwnd).c_str());
    Check(idle && PostMessageW(hwnd, WM_APP, 0, 0) && WaitForSingleObject(idle, 30000) == WAIT_OBJECT_0, "app window does not answer");
    CloseHandle(idle);
}

inline std::wstring CopyAs(const std::wstring& fixture, const wchar_t* name) {
    const auto path = std::filesystem::path(fixture) / name;
    std::filesystem::copy_file(Self(), path);
    return path.wstring();
}
}  // namespace AppFixture
