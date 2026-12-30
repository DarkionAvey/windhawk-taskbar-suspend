// Shared by the mod built as a DLL (unload-mod.cpp) and the program that loads
// and unloads it (unload-regression.cpp).
#pragma once
#include <windows.h>

// What Windows' own functions are in this test. They live in the program, as
// they live in taskbar.dll and JumpViewUI.dll, and outlast the mod.
struct WindowsFunctions {
    HRESULT (*getJumpViewParams)(void*, void*, void*, int, bool, void**);
    int (*getNumItems)(void*);
    void* (*getTaskItem)(void*, int);
    HWND (*getWindow)(void*);
    void* windowItemVtable;
    void (*contentsChanged)(void*, void*, void*);
    void (*dismissView)(void*, bool);
    void (*updateWindowProperties)(void*);
};
struct ModHooks {
    HRESULT (*getJumpViewParams)(void*, void*, void*, int, bool, void**);
    void (*contentsChanged)(void*, void*, void*);
};
struct Configuration {
    const wchar_t* hostPath;
    bool symbolsFound;
    WindowsFunctions windows;
    bool resumeOnUnload;
};
