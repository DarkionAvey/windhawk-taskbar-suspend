# Repository instructions

## General approach 
- Do not hardcode solutions just to satisfy the user requests. You should 
  investigate the issue in the broader sense and not just to say I fixed the
  exact behavior that the user talked about. You should also assess other similar
  situations where related bugs could arise. Do not implement weak and nonsenesical 
  approaches like timers with emperical intervals or assumed ui sizes; these should
  be wired to known broadcast events and dynamic retreval.
- If you do not have enough evidence of the cause of the issue, do not guess 
  and simply indicate to the user that you need further details or log dumps.
- When implementing new feature, assess what other aspects could be implemented
  along with it, to either improve stability or the usability to the user.
- Be conservative and smart with implementing code. Not every little request 
  needs a 100-line code change.
- Reuse existing methods and shared logic before writing new methods. Check
  existing callers before adapting shared code so their behavior is preserved.
- Call out behavior changes that conflict with existing behavior, defaults, or
  user expectations in the draft review summary. Explain what changes, when it
  changes, and why.
- Assess entangled messages and queues. Do not assume your regression tests cover
  real life usage scenarios.
- Do not create manufactured messages for regression tests. Use Windows’ default 
  handler and existing APIs to emulate IO. The unit tests often create artificial 
  settings that are not capturing the true behavior of the system.
- Implement best code practices. Do not wait for the user to spell it out for you.
- Keep the taskbar and its menu responsive: no waiting, process access or other
  unbounded work on their UI threads. Explorer's message thread only answers
  questions; the work thread does the work.
- Keep no record of suspended apps. The state is read from Windows each time, so
  that it stays right when the mod is turned off and on. The mark on the windows
  of apps the mod suspended only tells unloading which apps to resume.
- Anything that fails must leave the menu exactly as Windows built it. A click on
  our item must never reach Windows' own handler: the item is made from "Close
  window" and would close the app.
- Every hook holds a `lifetime::Call`, and unloading waits for them before the
  DLL goes. Do not add a hook, thread, window or callback without its teardown.
- Suspend logic follows Nyrna. Keep the origin comment on each ported function,
  and update `docs/nyrna/porting.md` with every port or deliberate difference.
- Never show hardcoded English (or any fixed-language) text to the user:
  message boxes, tooltips, captions, labels, notices. Load the text from
  Windows' own localized resources (LoadStringW on the owning system module,
  FormatMessageW for error text, property-system display names) and keep the
  resource identifier beside a comment naming its owner. When no localized
  resource exists, log the condition (behind the logging option) instead of
  inventing a fallback string. Log lines themselves stay English.
## Windhawk submission rules

The Windhawk mod checker rejects or flags these; keep the source clear of them.
- One statement per line where a line would be long: never pack three or more
  statements into one line of more than 150 characters (`tests/submission-lint.ps1` checks these rules before every regression run). Split them.
- Do not use `WH_EDITING`, do not `#undef`/redefine Windhawk symbols
  (`Wh_Log`, `Wh_GetIntSetting`, ...) and do not call `InternalWh_*` APIs.
- Never refer to files of this repository (`docs/`, `tests/`, `tools/`, probe or
  test file names) in the mod source. The Windhawk repository does not have them.
  Write the facts the code relies on in the comment itself, briefly.
  Links in the README and setting descriptions are allowed.

## Regression tests

- Read `tests/README.md` "Writing a regression" before adding a test. Every
  test is one line in `tests/regression-manifest.h` and runs in its own
  process; tests never rely on another test's state or order.
- Declare `PARALLEL`. `SERIAL(Regression::...)` is only for machine-wide state
  (input desktop, system settings)
  and is verified at run time: an unclaimed or undeclared resource fails the
  test. If a test fails only in parallel, find and isolate the shared state
  (private fixture, substituted API, per-process observation); never declare
  Serial to hide it, and never relax or retry an assertion.
- To check the whole suite, run `test-mod.bat` (it keeps going after ordinary
  failures and lists them all in one run). Do not run the full gate, fix the
  first failure and rerun everything again one failure at a time. Use
  focused `-Tests` runs only for the tests being changed.
- Before reporting a release, run the new test alone (`--test name`) and with the full suite at the default parallelism.
  The scripts derive it per machine
  (physical cores less four, at least two); do not hardcode a job count.
- **Every test must finish within the fixed 120-second limit. There are no
  per-test timeouts and the limit is never raised, "just to be safe" or
  otherwise.** If a test approaches the limit, split it into smaller manifest
  entries. A test that needs longer is a test to
  restructure, not an exception to grant. The runner rejects higher limits.
- A failure is final: tests run once, are never retried, and the first
  failure stops the whole run. Do not add retries or tolerance to hide flaky
  timing; find and fix the cause.
- Never poll for an outcome with a long deadline (for example 30 s): a wrong outcome then stalls the run for the whole deadline.
  Complete the work deterministically, wait only for the mod's own completion state, and judge the
  outcome once, failing at once. See tests/README.md "Writing a regression".
- A new or changed user option needs a test of its effect on a real app.
- Test against real processes and real windows (`tests/app-fixture.h`), not mocks
  of the Windows calls. They run on a private desktop, out of the user's sight.
- Never suspend a process that the test did not start.
- Do not write documents or thoughts or discoveries to 'tests/'. This dir is 
  strictly for tests. Move your thoughts to 'docs'.

## Source and release workflow

- `latest.cpp` is the current published Windhawk source. Read its `@version`
  header to determine the current release.
- Historical sources live in `previous-versions/`. Never edit or overwrite them.
  After successful publication, the build deletes all but the 15 newest source
  versions, including the published version. Preserve the retained files' bytes.
- Before editing the mod, run
  `powershell -NoProfile -ExecutionPolicy Bypass -File scripts/new-version.ps1`.
  This copies the newest source to the next numbered filename in the root and
  changes its version header. `-Version N.N.N` selects an explicit newer version.
  Continue an existing unfinished working version instead of creating duplicates.
- Edit the numbered working copy only. Do not edit `latest.cpp` directly.
- After the user confirms the draft, run
  `build.bat -SourceFile <working-version>.cpp` before reporting a release.
  This syncs README, links the Windhawk DLL, runs repository regressions and the
  full C++/DLL-unload suites, then moves all root version sources to
  `previous-versions/` and publishes an identical `latest.cpp`.
  Without `-SourceFile`, the command chooses the newest root working source or
  creates the next version if none exists.
- Failed tests leave the working source and diagnostic binaries available;
  they must not publish `latest.cpp`. Fix and rerun. Do not bypass this gate,
  overwrite an archive conflict, or report a release finalized after failure.
- Focused tests use `tests/run-regressions.ps1 -SourceFile <source>` and do not
  publish or archive. Always select the version being developed. Paths passed
  to scripts are repository-relative or absolute, independent of shell cwd.
- Toolchain discovery uses `-WindhawkDirectory`, `WINDHAWK_HOME`, Windows
  installed-app registration, PATH and Program Files locations. Add no local
  username, fixed drive, Codex runtime or private directory dependency.

## Documentation

- `README.md` is public user documentation and the source of the embedded
  Windhawk README. Keep it clean, minimal and focused on use and installation.
  **Do not turn README.md into a changelog, audit dump or test report.**
- Add user-readable changes to `CHANGELOG.md`. Keep technical
  investigations in `docs/`. Do not make it verbose.
  Do not write documents or thoughts or discoveries to 'tests/'. This dir is 
  strictly for tests.
 - For `CHANGELOG.md`, add change code for each changelog item, like ADDED/FIXED/IMPROVED/REMOVED.
  Group these with others, so that all ADDED items are together, then line break, 
  then IMPROVED items together, then line break, then FIXED items together, then line
  break, then REMOVED items together. This makes it easier for the user to read.
  The changelog should be natural common simple language.
- Do not hand-edit the embedded Windhawk README; the build replaces it from
  root `README.md`. Avoid C++ comment terminators in README content.
- Distinguish component tests from live behavior in Explorer. The tests never
  inject into Explorer or ShellExperienceHost.
- For `docs/`, follow `docs/README.md`: name documents by their content, not
  the mod version. Measured findings go in `docs/probes/`, open work in
  `docs/todo/TODO.md` (remove items when done), designs in `docs/design/`,
  test documentation in `docs/testing/`, and what was taken from Nyrna in
  `docs/nyrna/`.
