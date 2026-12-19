# XXXX. `std.app` file chooser limited to file types

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.22` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0971](0971-std-app-file-chooser.md)

## Context

The std.app.22 chooser opens on every file. The Lyric Studio port to AIL (kksimp/music) must
match its SwiftUI app, whose open panels offer only audio files ("Measure a song I own") or
JPEG and PNG pictures (the album cover). Without a filter the app can only refuse a wrong file
after the user picked it.

## Decision

1. `Picker` gains `types List[str]` (default empty): file extensions without the dot, in any
   case. Empty allows every file; a folder chooser ignores it.
2. For a file chooser with types, the `pick` line adds `"types":[...]`, lower-cased, without
   leading dots, blanks or repeats. With none the line is the same as before.
3. `pick_line(k) str` is public: the line `run` sends, for tests (like `popup_line`).
4. Hosts: macOS sets `allowedContentTypes` to `UTType(filenameExtension:)` of each; Linux adds
   a `GtkFileFilter` with `*.ext` patterns in both cases; Windows sets `OpenFileDialog.Filter`
   to one `*.ext;...` entry.

## Rejected alternatives

- **Uniform type names** (`public.audio`). Exact on macOS only; Linux and Windows filter by
  extension, so an app would need both and the three hosts would differ.
- **MIME types.** GTK takes them, but macOS and Windows map them back to extensions anyway,
  and an agent writes `"mp3"` more reliably than `"audio/mpeg"`.
- **Checking in the app after the pick.** The dialog still shows files the app refuses; the
  native filter is what the system's own apps do.

## Consequences

A `Picker` without `types` sends the same line as before. A host older than this change
ignores `types` and shows every file, so an app should still check what comes back.
