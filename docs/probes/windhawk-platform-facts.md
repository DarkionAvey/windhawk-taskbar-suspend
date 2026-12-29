# Windhawk platform facts

- `@architecture x86-64` also builds native ARM64 on ARM64 devices.
- Order at unload: `Wh_ModBeforeUninit` (hooks still work), hooks removed,
  `Wh_ModUninit`, DLL freed. After a failed `Wh_ModInit` the DLL is freed
  without `Wh_ModUninit`.
- Threads can still be inside a hooked function at `Wh_ModUninit` and return into
  the mod, so it waits for them.
- Windhawk loads and unloads mods on one thread per process. A stuck unload keeps
  every newer version out until that process restarts.
- Global objects need `clang::no_destroy`: process exit must not run destructors.
- Windhawk's checker reads only literal `WindhawkUtils::SYMBOL_HOOK name[]`
  arrays with the module named in the comment above. Use one array and one call
  per module; the symbol cache keeps only the last list.
- Windhawk's symbol folder grants AppContainers write access, so
  `ShellExperienceHost.exe` can use symbol hooks.
