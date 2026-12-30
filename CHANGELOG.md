# Changelog

## 1.0.1
- **IMPROVED** Turning the mod off or updating it no longer leaves an old copy in memory. If the taskbar menu is not responding, the mod waits for it.

- **FIXED** Turning the mod off while a taskbar menu was open left empty space in that menu.
- **FIXED** With several Explorer processes running, turning the mod off could resume an app twice.

## 1.0.0
- **IMPROVED** The item is now a button of its own above "End task" or "Close window", instead of a changed copy of a Windows item. The arrow keys work on it as before.
- **IMPROVED** The log now shows why the item is missing from a menu.

- **FIXED** The item was missing from the first menu opened after turning the mod on.
- **FIXED** The menu could have empty space.
- **FIXED** The item could stay in the menu after turning the mod off, which could crash the menu.
- **FIXED** Turning the mod off could wait forever for a menu that does not respond.
- **FIXED** Opening a menu could select the item when the first command cannot be used, so that Enter would suspend the app.

## 0.1.2
- **ADDED** Setting to keep apps suspended when the mod is turned off, removed or updated. By default they are still resumed.

## 0.1.1
- **IMPROVED** Turning the mod off, removing or updating it now resumes the apps that it suspended. Apps that another program suspended are left alone.

- **FIXED** A resumed app could come back with its window outside the screen.

## 0.1.0
- **ADDED** Suspend process and Resume process in the right-click menu of taskbar apps.
- **ADDED** Setting to minimize an app before suspending it and restore it afterwards.
