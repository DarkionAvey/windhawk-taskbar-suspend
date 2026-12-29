// The regression program: the selected mod source and every test, in one
// executable that also plays the apps and the menu's process.
#include <windhawk_api.h>
static int g_testMinimizeWindows = 1;
static int g_testResumeOnUnload = 1;
static int TestGetIntSetting(const wchar_t* name) {
    return !wcscmp(name, L"minimizeWindows") ? g_testMinimizeWindows : !wcscmp(name, L"resumeOnUnload") ? g_testResumeOnUnload : -1;
}
#define Wh_GetIntSetting TestGetIntSetting
// Gives one process another program's name. A copy under that name would not be
// on Windhawk's exclusion list, and Windhawk suspends threads while it loads.
#include <windows.h>
#include <cwchar>
static DWORD g_renamedPid;
static const wchar_t* g_newName;
static BOOL TestImageName(HANDLE process, DWORD flags, wchar_t* path, DWORD* size) {
    if (!g_renamedPid || GetProcessId(process) != g_renamedPid) return QueryFullProcessImageNameW(process, flags, path, size);
    *size = DWORD(swprintf(path, *size, L"C:\\Test\\%ls", g_newName));
    return TRUE;
}
#define QueryFullProcessImageNameW TestImageName
#ifndef MOD_SOURCE
#error Build with tests/run-regressions.ps1, which selects the mod source
#endif
#include MOD_SOURCE

#include <cstdio>
#include <filesystem>
#include <set>
#include "regression-registry.h"
#include "regression-guards.h"
#include "taskbar-smoke.h"
#include "nyrna-parity-smoke.h"
#include "regression-manifest.h"

static int RunTest(const Regression::Test& test) {
    std::filesystem::path fixture;
    int result = 1;
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        GUID id{};
        wchar_t name[40]{};
        Check(SUCCEEDED(CoCreateGuid(&id)) && StringFromGUID2(id, name, ARRAYSIZE(name)), "fixture name");
        fixture = std::filesystem::temp_directory_path() / (std::wstring(L"taskbar-suspend-regression-") + name);
        Check(std::filesystem::create_directory(fixture), "fresh private fixture directory");
        Regression::current = &test;
        test.run(fixture.wstring());
        Regression::CheckDeclaredResources();
        Check(!lifetime::g_calls, "a hook is still counted as running");
        printf("PASS: %s\n", Regression::Narrow(test.name).c_str());
        result = 0;
    } catch (const std::exception& error) {
        fprintf(stderr, "FAIL: %s\n", error.what());
        if (!Regression::failedIn.empty()) fprintf(stderr, "CONTEXT: %s\n", Regression::failedIn.c_str());
    } catch (const winrt::hresult_error& error) {
        fprintf(stderr, "FAIL: unexpected error %08X\n", unsigned(error.code().value));
    }
    std::error_code ignored;
    if (!fixture.empty()) std::filesystem::remove_all(fixture, ignored);
    fflush(nullptr);
    return result;
}

int wmain(int argc, wchar_t** argv) {
    const std::wstring command = argc > 1 ? argv[1] : L"";
    if (command == L"--list-tests") {
        // name, concurrency, gate, resources: consumed by run-regressions.ps1.
        std::set<std::wstring> names;
        for (const auto& test : kRegressions) {
            if (!names.insert(test.name).second) {
                fprintf(stderr, "FAIL: duplicate regression %ls\n", test.name);
                return 1;
            }
            printf("%ls\t%s\t%s\t%s\n", test.name, test.serial ? "serial" : "parallel",
                   test.gate == Regression::Gate::Release ? "release" : "focused", Regression::ResourceNames(test.serial).c_str());
        }
        return 0;
    }
    if (command == L"--app" && argc == 3) return AppFixture::RunApp(argv[2]);
    if (command == L"--menu-process" && argc == 3) return LinkSmoke::MenuProcess(wcstoul(argv[2], nullptr, 10));
    if ((command == L"--test" || command == L"--on-private-desktop") && argc == 3) {
        for (const auto& test : kRegressions) {
            if (wcscmp(test.name, argv[2])) continue;
            return command == L"--test" ? PrivateDesktop::Run(std::wstring(L"--on-private-desktop ") + argv[2]) : RunTest(test);
        }
        fprintf(stderr, "FAIL: unknown regression %ls\n", argv[2]);
        return 2;
    }
    fprintf(stderr, "Usage: --list-tests | --test <name>\nFull runs use tests/run-regressions.ps1, one process per test.\n");
    return 2;
}
