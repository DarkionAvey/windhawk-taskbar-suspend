# Test catalog

Every test runs in its own process on a private desktop. "App" means a real
process started by the test.

| Tests | What they check |
|---|---|
| `nyrna-*` | Nyrna's own tests, ported. [Mapping](../nyrna/porting.md#nyrnas-tests) |
| `process-tree`, `process-protected-child` | Children and grandchildren follow; protected ones keep running |
| `process-protected-names`, `process-critical` | Filter lists; Windows' critical processes on this PC |
| `process-reused-id`, `process-exited` | A process ID that now belongs to something else |
| `process-own-suspended-thread`, `process-foreign-thread`, `process-windows-on-two-threads` | How the suspended state is recognized |
| `process-inaccessible` | No item for an app that cannot be opened |
| `window-*` | Maximized, several, stubborn, hung, busy, closed "(Not Responding)" stand-in and off-screen windows |
| `link-between-processes`, `link-from-app-container` | The whole link from another process, also with a real AppContainer token |
| `link-tokens`, `link-encoding`, `link-without-explorer`, `link-stop-finishes-work` | Stale, repeated and invalid clicks; Explorer missing; stopping |
| `menu-*` | Item position, text, icon, click, other items, no item, released items, failures, unloading |
| `windows-texts`, `windows-glyphs` | The strings and icons exist in this Windows |
| `taskbar-buttons`, `taskbar-to-menu` | Windows of a button; both halves together, three rounds |
| `hosts`, `settings` | Process detection, live setting change |
| `unload` | The mod as a real DLL: failed start, resuming its own apps and no others, or none when the setting is off, marks left on windows with the setting on and off, off and on with a suspended app, stale menu, waiting for hooks, open menu outliving the mod, 20 toggles without leaks |

The menu and taskbar objects are stand-ins with the real call order and COM
interfaces. The `unload` test loads the real `taskbar.dll` and `JumpViewUI.dll`,
but does not hook them. The hook check verifies the symbol names.
