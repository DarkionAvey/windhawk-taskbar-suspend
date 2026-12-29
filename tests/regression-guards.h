// Included after the mod, so it applies to test code only. Machine-wide APIs
// claim their Regression::Resource; a Parallel test that calls one fails.
#pragma once
#include "regression-registry.h"

namespace Regression::Guarded {
inline UINT WINAPI Input(UINT count, LPINPUT inputs, int size) {
    Claim(InputDesktop, "SendInput");
    return ::SendInput(count, inputs, size);
}
inline BOOL WINAPI Cursor(int x, int y) {
    Claim(InputDesktop, "SetCursorPos");
    return ::SetCursorPos(x, y);
}
inline BOOL WINAPI Parameters(UINT action, UINT value, PVOID data, UINT update) {
    if (update) Claim(SystemSettings, "SystemParametersInfo with SPIF flags");
    return ::SystemParametersInfoW(action, value, data, update);
}
inline BOOL WINAPI Post(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (hwnd == HWND_BROADCAST) Claim(SystemSettings, "PostMessage(HWND_BROADCAST)");
    return ::PostMessageW(hwnd, message, wParam, lParam);
}
}  // namespace Regression::Guarded
#define SendInput Regression::Guarded::Input
#define SetCursorPos Regression::Guarded::Cursor
#define SystemParametersInfoW Regression::Guarded::Parameters
#define PostMessageW Regression::Guarded::Post
