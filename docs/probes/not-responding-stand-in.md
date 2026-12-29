# The "(Not Responding)" stand-in window

Measured on build 26300 with Wand, an Electron app, suspended with all its threads.

- Windows showed a window of class `Ghost`, titled "Wand (Not Responding)", owned
  by `dwm.exe`, which cannot be opened. The mod showed no menu item for Wand,
  while the same checks on Wand's own window gave "Resume".
- `HungWindowFromGhostWindow` (user32, exported, undocumented) returns the app's
  own window for the stand-in.
- On a private desktop Windows made no stand-in for a hung window within 20
  seconds, so the test substitutes this lookup.
