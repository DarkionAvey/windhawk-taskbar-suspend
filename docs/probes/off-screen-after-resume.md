# A resumed window outside the screen

Seen on build 26300 with Paint: resumed, responding, not minimized, no stand-in,
but at -32000,-32000 (Windows' place for minimized windows), which was also its
saved normal position.

With a test app, minimized and suspended for 8 seconds while something tried to
open its window, then resumed:

- One run ended like Paint. Another ended maximized with only the saved position
  at -32000. About 200 later runs did not repeat it.
- In a separate run a "(Not Responding)" stand-in appeared at -32000 just after
  the resume, while the window was being restored. That window ended up fine.

So the likely cause is a stand-in that Windows makes while it still takes the
resumed app for hung, and whose position goes to the window. This is not proven.
The mod waits for the app to answer before restoring, and checks the result.
