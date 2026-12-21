# 1644. `std.app` launcher mode and the `open` event

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GUI
- **Spec rules:** `std.app.46` ([std-app.md](../spec/std-app.md))
- **Amends:** [ADR 0838](0838-std-app-native-windows.md)

## Context

A std.app app is two processes: the AIL program, and the host it starts. Packed
as a macOS bundle, the bundle's executable is the program (or a script that runs
it). Launch Services sends that process the files to open (a double-click on a
document, a drop on the Dock icon), the Dock's clicks and the microphone
prompt's ownership, and a program without Cocoa can't take any of them. The
host meanwhile shows a second identity (`AIL App Host`, or a copy renamed with
`AIL_APP_NAME`), so a Dock icon pinned from the bundle is not the running app.
Found packaging Lyric Studio's AIL port (kksimp/Lyric-Studio PR 66): it can't
open `.lyric` files from Finder.

## Options considered

### Option A — the host is the bundle's executable and starts the program (chosen)
- **Pros:** one Cocoa process owns the bundle: name, icon, document events,
  Dock, notifications, microphone. The protocol and `std.app.run` don't change;
  the program starts a 60-line relay as its "host", which joins the real host
  over a Unix socket. Hosts a program starts itself behave as before.
- **Cons:** a third, tiny process; macOS only for now (Linux and Windows have
  no open-document events of this kind).

### Option B — `std.app` talks to a host that started it over inherited descriptors
- **Pros:** no relay process.
- **Cons:** `std.proc` children don't promise to inherit extra descriptors, and
  `run_with` would need a second transport beside `proc.Child`.

### Option C — the program handles Apple Events itself
- **Cons:** needs Cocoa in every program, or a native Apple Event reader in std;
  the Dock identity stays split.

## Decision

`EventKind.Open` (`open`, `text` = path). The macOS host enters launcher mode
when its bundle's `Info.plist` has `AILProgram` and its standard input is not a
pipe: it listens on a per-user Unix socket, starts the program with
`AIL_APP_HOST` = `ail-app-relay` beside it, `AIL_APP_RELAY` = the socket and
`AIL_APP_BUNDLE` = the bundle's path, and takes the relay's connection as its standard input and output. `open`
events wait until `start` has gone out.

## Rationale

AI understanding: the app sees one more event kind and nothing else changes.
Readability: a bundle is a plist and three files. Speed: the relay copies
bytes, well under a frame's time.

## Consequences

- Apps can claim document types (`CFBundleDocumentTypes`) and get the files.
- `tools/app-host/macos/run.sh` also builds `Contents/MacOS/ail-app-relay`.
- A new `EventKind` variant: an app with an exhaustive `match ev.kind` adds an `Open` arm (as for `Compose`, ADR 1631).
- Follow-up: Linux (`.desktop` `%F` arguments) and Windows (command-line paths)
  can send `open` the same way when an app needs it.

## Rejected alternatives

- B: needs descriptor inheritance std.proc does not promise, and a second transport.
- C: every program would need Cocoa, and the Dock would still show two apps.
