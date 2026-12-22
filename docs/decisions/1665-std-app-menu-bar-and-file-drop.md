# 1665. `std.app`: a native menu bar and files dropped on the window

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.50`, `std.app.51`, `std.app.18`, `std.app.46` ([std-app.md](../spec/std-app.md)); `attach.input.2`, `attach.input.3`, `attach.wire.10` ([std-attach.md](../spec/std-attach.md)); `std.screen.13`
- **Amends:** [ADR 0919](0919-attach-input-opt-in.md), [ADR 1621](1621-std-app-menu-entries.md)

## Context

ail-edit asked for a native menu bar with shortcuts, shadow and gradient drawing, and an event for
files dropped on its window. Its commands live today only in a context menu and in `key` handling, so
macOS shows SwiftUI's default menus, which do nothing in it.

## Decision

1. `App.menu_bar(self) List[BarMenu]`, empty by default. Its lines are the `MenuEntry` of context
   menus, which gains `key`, so an app can use the same entries for both.
2. A choice is the existing `popup` event with the reserved id `menubar`.
3. One spelling of a shortcut on every system: `cmd` is Command on macOS and Control elsewhere.
   `std.app` checks and orders it once (`menu_shortcut`), so the hosts only take prefixes off.
4. The host sees a shortcut before the focused control, so it never also arrives as `key`. Cut, Copy,
   Paste and Select All act on a `Field` that is being edited, because the user means the field.
5. The bar is its own line, `menus`, sent whole when it changes and before the first view.
6. Linux and Windows show the bar at the top of the window. In edge mode the app draws there, so
   the bar is hidden and its shortcuts stay; `start` and `resize` say which with `menu_bar`.
7. `App.drops(self) bool` turns file drops on. Each file is the existing `open` event with the canvas
   and the point. An app that already opens files from the system needs one more method.
8. Attach input takes `popup` and `open`, and `screen` lists the bar's entries. An agent can choose
   only what a person could: an entry that exists and is enabled.
9. No shadow or gradient op. `std.kit.panels` has `shadow` and `diagonal_gradient`, which add plain ops
   to a `kit.Canvas`, whose `ops` any canvas can use.

`serve.Watched`, which `ail run` uses by default, did not pass on `hover`, `edge`, `size`, `popup` and `pick`,
so they were lost under `ail run` and worked in a built program. It passes them on now, with the two
new methods.

## Rejected alternatives

- **New `EventKind` variants** (`Menu`, `Drop`). Each breaks every exhaustive `match` in the apps
  (kksimp/ail#2868), and both events mean what `popup` and `open` already mean.
- **Shortcuts per system** (`ctrl+s` on Linux, `cmd+s` on macOS). Three tables in each app, and the most
  likely mistake is a missing one.
- **Menus inside every `view` line.** Kilobytes per frame for something that rarely changes.
- **Showing the bar over an edge-mode app** on Linux and Windows. It would cover what the app draws, or
  move it down and undo edge mode.
- **Submenus.** No app needs one yet (ADR 1621); `MenuKind` can gain one later.
- **Drops always on.** Every app would show a copy pointer and then ignore the file.
- **Events while a file is dragged over the window.** Only highlighting needs them; add them when an
  app does.

## Consequences

An app that sets neither method sends the same lines as before. A host older than this change
skips `menus`, ignores `drops` and sends no `menu_bar`, which reads as `false`. A canvas called `menubar`
would get the bar's choices, so the id is reserved.
