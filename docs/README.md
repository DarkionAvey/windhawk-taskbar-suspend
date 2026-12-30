# Developer documentation

User documentation is the root [README.md](../README.md); release notes are in
[CHANGELOG.md](../CHANGELOG.md).

- **nyrna/**: [what comes from Nyrna and how to port an update](nyrna/porting.md)
- **design/**: [architecture](design/architecture.md)
- **probes/** (measured facts): [the taskbar menu](probes/taskbar-menu.md),
  [minimizing a hung app](probes/hung-window-minimize.md),
  [the "(Not Responding)" stand-in window](probes/not-responding-stand-in.md),
  [no notification of a suspension](probes/no-suspend-notification.md),
  [a resumed window outside the screen](probes/off-screen-after-resume.md),
  [suspending during thread creation](probes/suspend-during-thread-creation.md),
  [Windhawk](probes/windhawk-platform-facts.md)
- **testing/**: [test catalog](testing/test-catalog.md), [flaky tests](testing/flaky-tests.md)
- **tools/**: [reading Windows' own code](tools/README.md)
- **todo/**: [open work](todo/TODO.md)

Name a document by its content, not by the mod version.
