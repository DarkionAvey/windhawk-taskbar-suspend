// Link verification against the installed Windhawk host API (no editor stubs).
#define WH_MOD_ID L"taskbar-suspend"
#ifndef WH_MOD_VERSION
#error Build with tests/run-regressions.ps1 to supply the selected mod version
#endif
#include <windhawk_api.h>
extern "C" {
__declspec(dllexport) BOOL Wh_ModInit();
__declspec(dllexport) void Wh_ModAfterInit();
__declspec(dllexport) void Wh_ModSettingsChanged();
__declspec(dllexport) void Wh_ModBeforeUninit();
__declspec(dllexport) void Wh_ModUninit();
}
#ifndef MOD_SOURCE
#define MOD_SOURCE "../latest.cpp"
#endif
#include MOD_SOURCE
