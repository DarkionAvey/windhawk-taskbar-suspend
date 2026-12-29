# Is there a notification when a process is suspended?

Measured on build 26300. The kernel's ETW provider `Microsoft-Windows-Kernel-Process`
has events 11 (process suspended) and 12 (process resumed). A program without
administrator rights cannot enable that provider: `EnableTraceEx2` returned 5
(access denied), although the user was in Performance Log Users and the session
itself started. Explorer runs without those rights, so it cannot listen to them.
