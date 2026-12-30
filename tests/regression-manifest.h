// The single list of regressions. Each entry runs in its own process and on its
// own desktop; see tests/README.md "Writing a regression".
//
//   REGRESSION("kebab-name", PARALLEL, TestSomething(fixture))
//   REGRESSION("kebab-name", SERIAL(Regression::InputDesktop), TestSomething(fixture))
//   FOCUSED(...)  same, but only run on request (diagnostic probes).
//
// `fixture` is this process's private, empty directory.
#pragma once
#define PARALLEL 0u
#define SERIAL(resources) (static_cast<unsigned>(resources))
#define REGRESSION_ENTRY(gate, name, concurrency, ...) \
    {L"" name, concurrency, gate, [](const std::wstring& fixture) { __VA_ARGS__; }}
#define REGRESSION(name, concurrency, ...) REGRESSION_ENTRY(Regression::Gate::Release, name, concurrency, __VA_ARGS__)
#define FOCUSED(name, concurrency, ...) REGRESSION_ENTRY(Regression::Gate::Focused, name, concurrency, __VA_ARGS__)

inline constexpr Regression::Test kRegressions[] = {
    // Ported from Nyrna's own tests.
    REGRESSION("nyrna-suspends-running-app", PARALLEL, TestNyrnaSuspendsRunningApp(fixture)),
    REGRESSION("nyrna-resumes-suspended-app", PARALLEL, TestNyrnaResumesSuspendedApp(fixture)),
    REGRESSION("nyrna-explorer-is-refused", PARALLEL, TestNyrnaExplorerIsRefused(fixture)),
    REGRESSION("nyrna-suspend-failure", PARALLEL, TestNyrnaSuspendFailure(fixture)),
    REGRESSION("nyrna-resume-failure", PARALLEL, TestNyrnaResumeFailure(fixture)),
    REGRESSION("nyrna-minimizes-by-default", PARALLEL, TestNyrnaMinimizesByDefault(fixture)),
    REGRESSION("nyrna-preference-off", PARALLEL, TestNyrnaPreferenceOff(fixture)),
    REGRESSION("nyrna-external-change", PARALLEL, TestNyrnaExternalChange(fixture)),
    REGRESSION("nyrna-refreshes-before-toggle", PARALLEL, TestNyrnaRefreshesBeforeToggle(fixture)),
    REGRESSION("nyrna-toggle-all", PARALLEL, TestNyrnaToggleAll(fixture)),
    REGRESSION("nyrna-process-status", PARALLEL, TestNyrnaProcessStatus(fixture)),
    // Processes.
    REGRESSION("process-tree", PARALLEL, TestProcessTree(fixture)),
    REGRESSION("process-protected-child", PARALLEL, TestProtectedChild(fixture)),
    REGRESSION("process-protected-names", PARALLEL, TestProtectedNames(fixture)),
    REGRESSION("process-critical", PARALLEL, TestCriticalProcesses(fixture)),
    REGRESSION("process-reused-id", PARALLEL, TestReusedProcessId(fixture)),
    REGRESSION("process-exited", PARALLEL, TestExitedProcess(fixture)),
    REGRESSION("process-own-suspended-thread", PARALLEL, TestOwnSuspendedThread(fixture)),
    REGRESSION("process-foreign-thread", PARALLEL, TestForeignThread(fixture)),
    REGRESSION("process-windows-on-two-threads", PARALLEL, TestWindowsOnTwoThreads(fixture)),
    REGRESSION("process-inaccessible", PARALLEL, TestInaccessibleApp(fixture)),
    // Windows of apps.
    REGRESSION("window-maximized", PARALLEL, TestMaximizedWindow(fixture)),
    REGRESSION("window-visible-stays-put", PARALLEL, TestVisibleWindowStaysPut(fixture)),
    REGRESSION("window-two-of-one-app", PARALLEL, TestTwoWindowsOneApp(fixture)),
    REGRESSION("window-stubborn", PARALLEL, TestStubbornWindow(fixture)),
    REGRESSION("window-hung", PARALLEL, TestHungWindow(fixture)),
    REGRESSION("window-not-responding-stand-in", PARALLEL, TestNotRespondingStandIn(fixture)),
    REGRESSION("window-back-on-screen", PARALLEL, TestBackOnScreen(fixture)),
    REGRESSION("window-busy", PARALLEL, TestBusyWindow(fixture)),
    REGRESSION("window-closed", PARALLEL, TestClosedWindow(fixture)),
    // The link between the menu and Explorer.
    REGRESSION("link-between-processes", PARALLEL, TestLinkBetweenProcesses(fixture)),
    REGRESSION("link-from-app-container", PARALLEL, TestLinkFromAppContainer(fixture)),
    REGRESSION("link-tokens", PARALLEL, TestLinkTokens(fixture)),
    REGRESSION("link-encoding", PARALLEL, TestLinkEncoding(fixture)),
    REGRESSION("link-without-explorer", PARALLEL, TestLinkWithoutExplorer(fixture)),
    REGRESSION("link-stop-finishes-work", PARALLEL, TestLinkStopFinishesWork(fixture)),
    // The menu.
    REGRESSION("menu-item-placement", PARALLEL, TestMenuItemPlacement(fixture)),
    REGRESSION("menu-click", PARALLEL, TestMenuClick(fixture)),
    REGRESSION("menu-height", PARALLEL, TestMenuHeight(fixture)),
    REGRESSION("menu-open-before-the-mod", PARALLEL, TestMenuOpenBeforeTheMod(fixture)),
    REGRESSION("menu-arrow-keys", PARALLEL, TestMenuArrowKeys(fixture)),
    REGRESSION("menu-changes-while-open", PARALLEL, TestMenuChangesWhileOpen(fixture)),
    REGRESSION("menu-placement-failure", PARALLEL, TestMenuPlacementFailure(fixture)),
    REGRESSION("menu-stops-while-adding", PARALLEL, TestMenuStopsWhileAdding(fixture)),
    REGRESSION("menu-focus", PARALLEL, TestMenuFocus(fixture)),
    REGRESSION("menu-shared-with-another-mod", PARALLEL, TestMenuSharedWithAnotherMod(fixture)),
    REGRESSION("menu-without-item", PARALLEL, TestMenuWithoutItem(fixture)),
    REGRESSION("menu-releases-items", PARALLEL, TestMenuReleasesItems(fixture)),
    REGRESSION("menu-keeps-track-of-buttons", PARALLEL, TestMenuKeepsTrackOfButtons(fixture)),
    REGRESSION("menu-out-of-reach", PARALLEL, TestMenuOutOfReach(fixture)),
    REGRESSION("menu-removal-failure", PARALLEL, TestMenuRemovalFailure(fixture)),
    REGRESSION("menu-closes-before-resize", PARALLEL, TestMenuClosesBeforeResize(fixture)),
    REGRESSION("menu-thread-gone", PARALLEL, TestMenuThreadGone(fixture)),
    REGRESSION("menu-thread-hangs", PARALLEL, TestMenuThreadHangs(fixture)),
    REGRESSION("menu-build-failure", PARALLEL, TestMenuBuildFailure(fixture)),
    REGRESSION("menu-stops", PARALLEL, TestMenuStops(fixture)),
    REGRESSION("windows-texts", PARALLEL, TestWindowsTexts(fixture)),
    REGRESSION("windows-glyphs", PARALLEL, TestWindowsGlyphs(fixture)),
    // The taskbar and the mod as a whole.
    REGRESSION("taskbar-buttons", PARALLEL, TestTaskbarButtons(fixture)),
    REGRESSION("taskbar-to-menu", PARALLEL, TestTaskbarToMenu(fixture)),
    REGRESSION("resume-own-apps", PARALLEL, TestResumeOwnApps(fixture)),
    REGRESSION("hosts", PARALLEL, TestHosts(fixture)),
    REGRESSION("settings", PARALLEL, TestSettings(fixture)),
};
