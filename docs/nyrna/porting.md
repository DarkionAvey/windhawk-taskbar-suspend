# What comes from Nyrna, and how to port an update

The suspend logic follows [Nyrna](https://github.com/Merrit/nyrna) (GPL-3.0).
This page is enough to port a newer Nyrna without studying it again.

**Ported from commit `c395aae61d61da3ffefc9fc27f50f87a38b07913` (2026-05-26).**

## Port an update

```powershell
git clone https://github.com/Merrit/nyrna.git
```

```powershell
git -C nyrna diff c395aae61d61da3ffefc9fc27f50f87a38b07913 HEAD -- lib/native_platform/src/process/repository/src/win32_process_repository.dart lib/native_platform/src/process/repository/src/win32 lib/native_platform/src/win32/win32.dart lib/apps_list/cubit/apps_list_cubit.dart lib/active_window/src/active_window.dart pubspec.lock
```

```powershell
git -C nyrna diff c395aae61d61da3ffefc9fc27f50f87a38b07913 HEAD -- test/active_window test/apps_list/cubit test/native_platform
```

1. An empty first diff means there is nothing to port. In `pubspec.lock` only
   `win32_suspend_process` matters (1.1.0 at the commit above).
2. For each change, find the function below and check "Deliberate differences"
   before copying it.
3. Port changed tests the same way.
4. Update the commit and the tables here.

## Where each part went

| Nyrna | Mod | Purpose |
|---|---|---|
| `win32_process_repository.dart` `suspend`, `resume` | `process::Suspend`, `process::Resume`, `process::ApplyToTree` | The process, then its children, recursively. The result is that of the process itself |
| same, `_getChildProcesses` | `process::Children` | Toolhelp snapshot by parent ID |
| same, `_getExecutableName` | `process::ExecutableName` | |
| `win32_suspend_process` (package) | `process::Call` | `NtSuspendProcess`, `NtResumeProcess` |
| `NativeLibrary.cpp` `IsProcessSuspended` | `process::IsThreadSuspended`, `app::IsSuspended` | Thread state Wait with reason Suspended |
| `win32.dart` `_filteredWindows` | `process::kNyrnaFilteredWindows` | Programs that are never suspended, same order |
| `win32.dart` `minimizeWindow`, `restoreWindow` | `window::Minimize`, `window::Restore` | |
| `apps_list_cubit.dart` `_suspend`, `_resume`, `_minimize`, `_restore` | `app::Suspend`, `app::Resume` | Minimize, then suspend, restore on failure. Resume, then restore on success |
| `apps_list_cubit.dart` `toggle`, `_refreshWindowProcess` | `app::Run` | The state is read again before acting |
| `apps_list_cubit.dart` `toggleAll` | `app::MakePlan` | Only the instances in the same state |
| `active_window.dart` | not ported | Uses a saved process ID; see below. Its 500 ms delay and Explorer check are the same as above |

## Deliberate differences

| Nyrna | Mod | Why |
|---|---|---|
| Any suspended thread makes an app suspended | The threads that own its taskbar windows must be | Apps may keep a suspended thread of their own, and other programs can start a new thread in a suspended app |
| `ActiveWindow` stores the process ID and window of what it suspended | No list. The app's windows carry a mark, only used to resume it when the mod unloads | A stored list is wrong after the mod is turned off and on |
| Children by parent ID only | They must also be younger than the parent | Windows reuses process IDs |
| Children are not filtered | Protected children and what they started keep running | A child can be Explorer or a driver tool |
| Fixed filter list | Also the shell's own processes, critical processes and any whose name cannot be read | The mod lives in the shell |
| `SW_FORCEMINIMIZE` | `SW_MINIMIZE`; a hung window is left alone | Forcing it on a hung window hides it without minimizing it, and it stays lost |
| Acts on the window it is given | A "(Not Responding)" stand-in is mapped to the app's own window | The taskbar button of a hung app holds the stand-in, which belongs to `dwm.exe` |
| Always waits 500 ms after minimizing | Waits for the minimize event, 500 ms at most | Usually much faster |
| Restores right after resuming | Waits for the app to answer first, 500 ms at most, and puts a window that ends up outside every screen back in its place | Windows still takes the app for hung at first, and the window can stay lost |
| `SW_RESTORE` always | A maximized window stays maximized | `SW_RESTORE` would make it smaller |
| `toggle` does the opposite of the state it finds | A click only does what its text said | The state can change while the menu is open |

## Nyrna's tests

Nyrna tests with mocks and has no tests for its Windows process code. The ported
tests check the same outcomes with real apps
([nyrna-parity-smoke.h](../../tests/nyrna-parity-smoke.h)).

| Nyrna test | Here |
|---|---|
| active_window: suspends normal window | `nyrna-suspends-running-app` (saving the ID does not apply) |
| active_window: explorer.exe executable aborts on Win32 | `nyrna-explorer-is-refused` |
| active_window: suspend failure returns false | `nyrna-suspend-failure` |
| active_window: no flag or preference defaults to minimizing | `nyrna-minimizes-by-default` |
| active_window: no flag & preference=false does not minimize | `nyrna-preference-off` |
| active_window: resumes suspended window | `nyrna-resumes-suspended-app` |
| active_window: failed resume returns false | `nyrna-resume-failure` |
| apps_list: process changed externally updates state | `nyrna-external-change` |
| apps_list: toggle suspends / resumes correctly | `nyrna-suspends-running-app`, `nyrna-resumes-suspended-app` |
| apps_list: adds InteractionError to window on failure | `nyrna-suspend-failure` (there is no error display) |
| apps_list: toggleAll, all three | `nyrna-toggle-all` |
| process: status is normal | `nyrna-process-status` |
| linux_process_repository: status, exists, suspend, resume | `nyrna-process-status`, `nyrna-suspend-failure`, `nyrna-resume-failure` |

Not applicable: the `--no-minimize` flag (no command line), "active window being
Nyrna" (no window of our own), and tests of Nyrna's window list, sorting,
favorites, hidden windows, hotkeys, tray, storage, themes, updates, logs, Linux
and Flatpak.
