# Minimizing the window of a hung app

Measured on build 26300 with a test app whose window thread sleeps, once
`IsHungAppWindow` was true.

| Step | `IsIconic` | `IsWindowVisible` |
|---|---|---|
| Before | no | yes |
| `ShowWindow(SW_FORCEMINIMIZE)` | no | **no** |
| 500 ms later | no | no |
| `ShowWindowAsync(SW_RESTORE)` | no | no |

Windows hides the window and does not mark it as minimized. `SW_MINIMIZE`
through `ShowWindow` blocks the caller instead. So a hung window is not minimized.
