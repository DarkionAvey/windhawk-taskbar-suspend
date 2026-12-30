# How Windows 11 builds the taskbar's right-click menu

Read from the binaries and public symbols of build 26300 (December 2026).

## Who draws it

- `C:\Windows\ShellExperiences\JumpViewUI.dll` (C++/CX, system XAML), loaded in
  `ShellExperienceHost.exe`. That process is an AppContainer, so it cannot open
  other processes. Explorer must do the suspending.
- `StartMenuExperienceHost.exe` loads the DLL too, but not for this menu.

## The list with Unpin, End task and Close window

- `TaskbarJumpListFrameViewModel::Initialize` builds it. Its only caller is
  `TaskbarJumpListFrame::OnJumpListContentsChanged`, possibly several times per
  menu. Order: app, pin, End task (only with the developer setting), Close window.
- Each entry is a `SystemItemViewModel` that owns a `SystemItemBase`. Its
  constructor reads `DisplayName` for the tooltip.
- `Initialize` ends with `SystemItems::set(IObservableVector<...>)`, which has no
  other caller. The collection is a `Platform::Collections::Vector`, which
  implements `IBindableVector`.
- `DisplayName` and `Glyph` are separate functions per item class (not folded),
  and return an `HSTRING` that the caller owns.
- A click goes to `TaskbarJumpListFrame::OnSystemItemListItemClicked`, then
  `ActivateAsync`, then `DismissView(true)` for the window commands.

## How it gets its size

- `OnJumpListContentsChanged` fills the list, moves the focus into it, and queues
  `UpdateWindowProperties`, the only place that sizes the window. That calls
  `MeasureDesiredSize` once: the height is the whole page's desired height. Content
  that comes later gets no room until `UpdateWindowProperties` runs again.
- `UpdateWindowProperties` catches and logs its own errors. Called while the thread
  handled a message sent by another thread, it left the window at its old height
  (live test on build 26300: 340 before and after, list 290 to 232). Queued on the
  thread's dispatcher, it gave 282. The top edge stays, so the menu ends higher up.
- The page is reused. The list is `SystemItemList`; its header is free. A header
  set before the list is filled was measured and shown correctly in a live test.
- `TaskbarJumpListFrame::OnKeyDown` looks for `ListView` children when the arrow
  keys are used, so do not add another list to the menu.

- Windows freezes ShellExperienceHost.exe while none of its windows is open: all
  threads were suspended. A mod turned on meanwhile started only with the next menu.

## Which button

- In Explorer, `taskbar.dll!CTaskListWnd::_GetJumpViewParams` runs just before
  the menu opens, with the button group and the item (null for a combined button).
- `CTaskBtnGroup::GetNumItems` and `CWindowTaskItem::GetWindow` share their code
  with unrelated functions: call them, never hook them.
- Store apps use `CImmersiveTaskItem`; the vtable tells them apart.

## Text

Resource Monitor's `wdc.dll` has the localized strings: 32437 "Suspend process"
and 32442 "Resume process".
