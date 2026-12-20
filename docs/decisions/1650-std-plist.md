# 1650. `std.plist`: binary and XML property lists read as Json

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); numbers reserved by the designer; asked for by the music app (Lyric Studio)
- **Topic:** 17 — Standard library
- **Spec rules:** [std.plist.1, std.plist.2](../spec/std-plist.md)

## Context

The music app imports the Swift app's settings from its preferences file, which macOS
writes as a binary property list. `std.xml` reads XML plists; nothing read binary ones, so
the app ran `defaults export`.

## Decision

`plist.parse(data) Json ! PlistError` reads `bplist00` (std.plist.1) or XML (std.plist.2):
dict = object, array and set = array, integer and real = number, date = seconds since 2001,
data = base64 text, UID = number. Every offset, reference and length is checked; nesting
past 512 levels fails. No writer yet.

## Consequences

- `tests/cases/std_plist`: a plistlib-written binary list, an XML list, three broken inputs.

## Rejected alternatives

- **`defaults` or `plutil`**: macOS only and a process per read.
- **A value enum of its own**: `Json` has every shape but date and data, and keeps
  `j.str("key")` and the JSON tools working.
