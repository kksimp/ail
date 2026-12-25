# 1634. `fs.write_atomic`: replace a file through a rename

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; files
- **Spec rules:** `std.fs.57` ([17-std.md](../spec/17-std.md))

## Context

Programs that keep state in a file (settings, a document, a queue) must not lose it when the
program dies halfway through `fs.write_text`, which truncates first. Every such program wrote
the same helper: write `path.tmp-N`, then `fs.rename` it over `path`. The Lyric Studio port to
AIL (kksimp/music, `studio/src/jsonx`) has it for its songs, profiles, presets and prefs, as the
Swift app it replaces had `Data.write(options: .atomic)`. Kaleb asked that helpers the port
needs that other programs would want go to std.

## Decision

1. `fs.write_atomic(path str, text str) ! IoError` writes `text` to `path` + `.tmp-` + 12
   random hex digits in the same directory, then renames it over `path` (std.fs.11 replaces a
   file on every platform). On a failure it removes the new file, leaves `path` as it was, and
   the `IoError` names `path`. An existing file's permission bits carry over (added later):
   otherwise replacing a private file, such as a key, would make it readable by everyone.
2. It takes `str` only. `bytes` share the string layout in the runtime, but a second name
   (`write_atomic_bytes`) waits for a program that needs it.
3. It does not create missing directories, as `write_text` does not, and does not flush to the
   disk, as Swift's `.atomic` and the usual helper do not. `fs.sync(path)` flushes when a
   program needs it to survive power loss as well as a crash.
4. A runtime function of its own (`rt/native/fsatomic.ail`), not AIL code over `write_text`
   and `rename`, so the policy check (`fs.write`) and the error name `path` once and the
   temporary name is random like `make_temp_dir`'s.

## Rejected alternatives

- **Make `write_text` atomic.** It would change a decided rule (std.fs.2), break writing into
  a file another process holds open (a rename gives it a new inode), lose a file's links and
  ownership, and cost a rename on every write.
- **Flush before the rename.** `F_FULLFSYNC` on macOS takes tens of milliseconds; an app
  saving a document every second would feel it. A caller can add `fs.sync`.
- **A fixed temporary name (`path.tmp`).** Two writers of the same path would share it.

## Consequences

Apps drop their own helper. The temporary file can be left behind only if the process dies
between the write and the rename; its name says what it was.
