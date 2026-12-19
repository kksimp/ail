# 1621. `std.app` structured menus: separators, headings, check marks, disabled items

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.18` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0932](0932-std-app-click-count-and-menus.md)

## Context

A `Popup` (std.app.18) is a flat list of labels. The Lyric Studio port to AIL (kksimp/music)
must look like its SwiftUI app, whose menus have dividers, section headings
(`Section("Built in")`), check marks on the current choice (playback speed, track rows) and
disabled items. SwiftUI shows an `NSMenu`, so the host's native menu looks the same once it
can carry those. Without them an app either draws its own menu (which never matches the
system's) or fakes marks in the label text.

## Decision

1. `Popup` gains `entries List[MenuEntry]` (default empty). `MenuEntry` is `kind`
   (`MenuKind.Item`, `Separator`, `Heading`), `id`, `label`, `checked` (default false) and
   `enabled` (default true); `menu_item(id, label)`, `menu_separator()` and
   `menu_heading(label)` build them.
2. When `entries` is not empty, the `popup` line carries them as
   `"entries":[{"kind","id","label","checked","enabled"}]` and the host shows them in place of
   `items`. The answer's `text` is the chosen item's `id`, so two items may share a label.
3. `popup_line(p) str` is public: the line `run` sends, for tests (like `clipboard`).
4. Hosts: macOS uses `NSMenuItem.separator()`, `NSMenuItem.sectionHeader` (macOS 14; a
   disabled item before), `state = .on` and `isEnabled` with `autoenablesItems` off; Linux
   GTK separator, insensitive and check menu items; Windows `ToolStripSeparator`, a bold
   disabled heading, `Checked` and `Enabled`.

## Rejected alternatives

- **Markup in `items` strings** (`"-"` for a separator, `"✓ "` for a check). A label could
  never be `-`, and an agent must learn a hidden syntax; a struct says what it is.
- **Replacing `items` with `entries`.** Every existing app (ail-llm's chat window) builds
  `Popup` with `items`; keeping both costs one field and breaks nothing.
- **A drawn menu in the app.** It can't match the system menu's look, blur, keyboard
  navigation and accessibility.
- **Submenus and destructive (red) items.** No app needs them yet.

## Consequences

`Popup` with `items` alone sends the same line as before. Hosts older than this change show
nothing for an entries-only menu (an empty `items`) and answer dismissed.
