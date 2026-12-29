// One manifest entry is one regression. The runner starts every entry in its
// own process on its own private desktop, so mod globals, window classes, apps
// and windows can never leak from one test into another or onto the user's screen.
//
// Concurrency is declared, then enforced at run time:
//   * Parallel (the default). The test may run beside any other test.
//   * Serial(resources). Only for machine-wide state that no process can
//     isolate. Code that touches such state calls Claim(); a Parallel test that
//     claims fails, and a Serial test that never claims a declared resource
//     also fails. Serial is therefore neither optional nor a safe default.
// See tests/README.md "Writing a regression" before adding entries.
#pragma once
#include <windows.h>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace Regression {
enum Resource : unsigned {
    // The user's interactive input desktop: foreground activation, injected
    // input or cursor movement. The private desktops of tests are not this.
    InputDesktop = 1u << 0,
    // Machine/user settings: SystemParametersInfo(SPI_SET*), HKCU writes or
    // WM_SETTINGCHANGE broadcasts that other processes would observe.
    SystemSettings = 1u << 1,
};
struct ResourceName {
    Resource bit;
    const char* name;
};
inline constexpr ResourceName kResources[] = {{InputDesktop, "input-desktop"}, {SystemSettings, "system-settings"}};

inline std::string ResourceNames(unsigned mask) {
    std::string names;
    for (const auto& resource : kResources) {
        if (mask & resource.bit) {
            names += (names.empty() ? "" : ",") + std::string(resource.name);
        }
    }
    return names;
}

enum class Gate { Release, Focused };
struct Test {
    const wchar_t* name;
    unsigned serial;  // 0 = parallel; otherwise the resources that require it.
    Gate gate;
    void (*run)(const std::wstring& fixture);
};

inline const Test* current = nullptr;
inline unsigned claimed = 0;

inline std::string Narrow(const std::wstring& text) {
    std::string result(size_t(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), nullptr, 0, nullptr, nullptr)), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), int(text.size()), result.data(), int(result.size()), nullptr, nullptr);
    return result;
}

// Fixtures call this when they touch machine-wide state.
inline void Claim(Resource resource, const char* use) {
    if (!current) return;
    if (!(current->serial & resource)) {
        const std::string name = ResourceNames(resource);
        throw std::runtime_error("CONCURRENCY: " + Narrow(current->name) + " uses machine-wide resource '" + name + "' (" + use +
                                 ") but is not declared Serial(" + name + "). Isolate it, or declare it in tests/regression-manifest.h");
    }
    claimed |= resource;
}

// A Serial declaration must be backed by actual use of every declared resource.
inline void CheckDeclaredResources() {
    if (!current || !(current->serial & ~claimed)) return;
    throw std::runtime_error("CONCURRENCY: declared Serial(" + ResourceNames(current->serial & ~claimed) +
                             ") but never used it; the test is parallel-safe, declare it Parallel");
}

// Nested, human-readable context printed with a failure, e.g. "app=two windows".
inline thread_local std::vector<std::string>* context = nullptr;
struct Scope {
    std::vector<std::string> storage, *previous = context;
    explicit Scope(std::string text) {
        if (previous) storage = *previous;
        storage.push_back(std::move(text));
        context = &storage;
    }
    ~Scope() { context = previous; }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
};
inline std::string failedIn;  // The context is gone once the exception is caught.
inline std::string ContextText() {
    std::string text;
    if (context) for (const auto& part : *context) text += (text.empty() ? "" : " / ") + part;
    return text;
}
}  // namespace Regression

inline void Check(bool good, const std::string& message) {
    if (good) return;
    Regression::failedIn = Regression::ContextText();
    throw std::runtime_error(message);
}
