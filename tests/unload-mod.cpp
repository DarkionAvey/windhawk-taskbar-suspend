// The selected mod source as the DLL that Windhawk loads, with exports for the
// calls that Windhawk makes. Only the symbol lookup and the name of the host
// process are substituted.
#include <windhawk_api.h>
#include <windhawk_utils.h>
#include "unload-interface.h"

static Configuration g_configuration;
static DWORD TestHostPath(HMODULE, wchar_t* path, DWORD size) {
    wcscpy_s(path, size, g_configuration.hostPath);
    return DWORD(wcslen(path));
}
static int TestGetIntSetting(const wchar_t* name) { return wcscmp(name, L"resumeOnUnload") || g_configuration.resumeOnUnload; }
namespace WindhawkUtils {
static bool TestHookSymbols(HMODULE module, const SYMBOL_HOOK* hooks, size_t count);
}
#define GetModuleFileNameW TestHostPath
#define Wh_GetIntSetting TestGetIntSetting
#define HookSymbols TestHookSymbols
#ifndef MOD_SOURCE
#error Build with tests/run-regressions.ps1, which selects the mod source
#endif
#include MOD_SOURCE

static bool WindhawkUtils::TestHookSymbols(HMODULE module, const SYMBOL_HOOK*, size_t) {
    if (!module || !g_configuration.symbolsFound) return false;
    const WindowsFunctions& windows = g_configuration.windows;
    taskbar::GetJumpViewParams_Original = windows.getJumpViewParams;
    taskbar::GetNumItems = windows.getNumItems;
    taskbar::GetTaskItem = windows.getTaskItem;
    taskbar::GetWindow = windows.getWindow;
    taskbar::g_windowTaskItemVtable = windows.windowItemVtable;
    menu::Initialize_Original = windows.initialize;
    menu::SetSystemItems_Original = windows.setSystemItems;
    menu::CloseDisplayName_Original = windows.closeDisplayName;
    menu::CloseGlyph_Original = windows.closeGlyph;
    menu::EndTaskDisplayName_Original = windows.endTaskDisplayName;
    menu::OnItemClicked_Original = windows.onItemClicked;
    menu::DismissView_Original = windows.dismissView;
    return true;
}

extern "C" {
__declspec(dllexport) BOOL Init(const Configuration* configuration) {
    g_configuration = *configuration;
    const BOOL initialized = Wh_ModInit();
    return initialized;
}
__declspec(dllexport) void Before() { Wh_ModBeforeUninit(); }
__declspec(dllexport) void Uninit() { Wh_ModUninit(); }
__declspec(dllexport) void Hooks(ModHooks* hooks) {
    *hooks = {taskbar::GetJumpViewParams_Hook, menu::Initialize_Hook, menu::SetSystemItems_Hook, menu::CloseDisplayName_Hook,
              menu::OnItemClicked_Hook};
}
}
