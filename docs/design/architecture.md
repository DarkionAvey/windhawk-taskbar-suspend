# Architecture

One mod in two processes. See [the menu's internals](../probes/taskbar-menu.md).

```
explorer.exe                              ShellExperienceHost.exe
right-click: remember the button's        menu is built: ask Explorer
windows, new token             <--------- Query
read the state, answer         ---------> token + Suspend/Resume, or no item
work thread: suspend/resume    <--------- Run (token + action) on click
```

## The item

The item types cannot be created from outside, so the menu's own code builds the
list twice. "Close window" of the first list becomes our item, and the first list
is never shown. While the item lives, the text and icon functions answer for it,
and its click never reaches Windows (it would close the window). Any failure
leaves the menu as Windows built it.

## The link

A message-only window in Explorer. It allows its two messages from AppContainers.
A token belongs to one opened menu and works once; tokens start from the clock,
so one from before a reload does not match. The answer is limited to 250 ms: then
the menu opens without the item.

## No list of suspended apps

The state comes from Windows whenever a menu opens and again before acting. The
mod remembers nothing, so it is right after being turned off and on, after an
Explorer restart, and when another program suspends or resumes the app.

## Loading and unloading

| Step | Explorer | ShellExperienceHost |
|---|---|---|
| Init | Load `taskbar.dll`, hook, start the message and work threads | Load `JumpViewUI.dll`, hook |
| BeforeUninit | Stop taking clicks, finish taken ones, join both threads | Add no new items, remove existing ones on their own thread |
| Uninit | Wait for running hooks, release the DLL | same |

Unloading resumes the apps that the mod suspended, since the menu to do it from
goes away. They are found by a window property that the mod sets on their windows
when it suspends them. Windows keeps it, so it also works after Explorer
restarted, and it goes away with the app. Only apps that are still suspended are
resumed. Apps that another program suspended have no mark and stay suspended.
Unloading removes every mark, also when an app cannot be resumed.
One case is wrong: another program resumes the app and suspends it again; it
still has the mark and is resumed. Updating the mod unloads it too,
so the setting `resumeOnUnload` can turn the resuming off. Apps that
stay suspended then keep their marks, so that the next version still knows them as
its own; all other marks are removed.

