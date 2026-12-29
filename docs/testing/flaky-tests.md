# Flaky tests

None known. The build reads [tests/flaky-tests.txt](../../tests/flaky-tests.txt).

When a release build fails only on listed tests, it runs them once against the
published `latest.cpp`:

- **Fails there too:** `RESTART NEEDED`. Restart Windows and build again.
- **Passes there:** `DRAFT REGRESSION`. Treat it as a bug in the draft.

The build stays failed either way. List a test only after it has also failed on a
published version, and remove it once the cause is fixed.
