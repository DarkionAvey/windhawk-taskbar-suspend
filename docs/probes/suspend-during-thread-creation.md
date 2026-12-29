# Suspending a process that is creating a thread

Measured on build 26300 with a test app suspended right after its window showed.
In 4 of 564 runs one thread, created at that moment, was not suspended
(count 0) or was suspended twice (count 2: once by its creator, which starts it
suspended). `NtSuspendProcess` leaves this gap, so Nyrna has it too. The mod reads
the state from the threads that own the windows, which are not affected, and
such a thread continues normally after the resume.

The threads came from Windows' text input (msctf). The test app turns that off,
so that it has no threads that start late.
