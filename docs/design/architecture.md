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

The item is a button of the mod's own above "End task", or else above "Close
window", found by the automation IDs `EndTask` and `Close`. The row below it gets a
wider top margin, and the button lies over that gap. The button is in a canvas in
the footer of the list, or in the header when another mod uses the footer, so it
is never inside a row whose command a click could run. When the item goes, the
row gets its own margin back. Windows can give a row to another command while the
menu is open; the mod then moves the gap. If anything fails, the item goes.

Windows sizes the menu once, when it fills the list. The rows get their layout
later, so the mod opens the gap then and has Windows size the menu again.

Windows freezes ShellExperienceHost.exe while none of its windows is open. A mod
that is turned on then starts only when the next menu wakes the process, and that
menu can be filled before the hooks are there. After its start the mod therefore
looks for an open menu page and adds the item there.

XAML may only be used on its own thread. Each item keeps the window of its
thread, so that unloading can always reach it: an item left behind would call
unloaded code. `EnumWindows` and `EnumThreadWindows` leave out the windows of
ShellExperienceHost.exe; `FindWindowEx` finds them.

Windows focuses the list when a menu opens. The item passes that focus on to the
first row that can take it, or Enter would suspend the app.

The list's arrow keys only know its own rows, so the mod handles Up and Down in
the list's `PreviewKeyDown` where the move passes the item. Windows does the rest.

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

XAML can call or release a handler after it was taken off. Unloading therefore
also waits until XAML has released every handler of the mod. It waits
for a hung menu thread too, without a limit: freeing the DLL earlier would leave the
menu with handlers whose code is gone, and keeping it would leave a copy behind at
every update. The menu's thread never waits for the unloading. An item that could
not be reached goes when Windows fills its menu again, as the hooks still work. Each
part of an item is removed on its own; what fails stays listed for the next try.

The menu gets its new size through the thread's dispatcher, not while the thread
handles the message from the unloading thread: COM refuses calls to other apartments
there, and Windows then keeps the old size without an error.

Unloading resumes the apps that the mod suspended, since the menu to do it from
goes away. Only the Explorer process with the taskbar does it, so that no app is
resumed twice. They are found by a window property that the mod sets on their windows
when it suspends them. Windows keeps it, so it also works after Explorer
restarted, and it goes away with the app. Only apps that are still suspended are
resumed. Apps that another program suspended have no mark and stay suspended.
Unloading removes every mark, also when an app cannot be resumed.
One case is wrong: another program resumes the app and suspends it again; it
still has the mark and is resumed. Updating the mod unloads it too,
so the setting `resumeOnUnload` can turn the resuming off. Apps that
stay suspended then keep their marks, so that the next version still knows them as
its own; all other marks are removed.

