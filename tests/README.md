# Building and testing

Requires Windows 11 x64 and a Windhawk installation with its bundled Compiler
and matching x64/ARM64 Engine import libraries.

- [Test catalog](../docs/testing/test-catalog.md): what each test checks.
- [Flaky tests](../docs/testing/flaky-tests.md)

## Release

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/new-version.ps1
```

```powershell
.\build.bat -SourceFile <version>.cpp
```

`build.bat` embeds the root README.md, runs the repository checks, compiles for
ARM64 (compile check only) and x64, and runs all tests. Only when everything
passes does it archive the root sources to `previous-versions/` and publish
`latest.cpp` and the Windhawk export. A failure publishes nothing.

`test-mod.bat` runs the same checks, keeps going after ordinary failures and
asks before publishing. The hook check (`HOOK CHECK:` lines) looks for the hooked
names in other Windows versions; it is advisory and never changes a result.

## Running tests

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-regressions.ps1 -SourceFile <version>.cpp
```

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-regressions.ps1 -SourceFile <version>.cpp -Tests menu-click,unload
```

- Each test runs once. The first failure stops the run; failures are never retried.
- Injected modules, blocked launches or incomplete cleanup make a run **pending**,
  which also blocks publication. Run from an ordinary terminal.
- Windhawk must not load into the test programs, and the build and tests stop at once
  when these names are missing from its list. Add `suspend-regression.exe` and
  `unload-regression.exe` to its process exclusion list (Settings, Advanced settings,
  More advanced settings). While it loads, Windhawk suspends the threads of a program
  for a moment, which a test can take for the mod's work. So start the apps that a
  test suspends with `Self()`, and give them another name with `g_newName`. `CopyAs`
  is for tests that do not look at threads.
- Results stay in the printed directory. Focused runs never publish.
- `-Coverage` needs `llvm-cov`/`llvm-profdata` matching Windhawk's Clang.
- The toolchain comes from `-WindhawkDirectory`, `WINDHAWK_HOME`, the registered
  installation, PATH or Program Files.

## Writing a regression

1. Write `static void TestSomething(const std::wstring& fixture)` in a
   `tests/*-smoke.h` header included by `suspend-regression.cpp`.
2. Add one line to `tests/regression-manifest.h`.
3. Run it alone, then with the full suite.
4. Describe it in the [test catalog](../docs/testing/test-catalog.md).

- **120 seconds is a fixed ceiling.** Split a test that gets near it.
- **Declare Parallel.** Every test has its own process, desktop and `fixture`
  directory. `SERIAL(Regression::InputDesktop | SystemSettings)` is only for
  machine-wide state and is enforced at run time.
- **Use real apps.** `AppFixture::App` starts this program as an app with real
  windows. Never suspend a process that the test did not start: the job object
  ends them all with the test.
- **Expect independently.** `AppFixture::SuspendCounts` asks Windows' own suspend
  counter, not the functions under test.
- **Judge an outcome once its work has completed.** Never poll for the outcome.
- Wrap loops in `Regression::Scope scope("round 2")`; the text is shown on failure.

## What tests establish

Tests never install the mod or inject into Explorer. Confirm the real menu in
Windows after installing the mod.
