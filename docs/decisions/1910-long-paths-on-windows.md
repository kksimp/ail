# 1910. Long paths work in std.fs on Windows

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library, std.fs
- **Spec rules:** std.fs.62, std.proc.1 ([17-std](../spec/17-std.md))

## Context

Windows refuses a path of about 260 characters unless it is written with the
`\\?\` prefix, or the machine's `LongPathsEnabled` setting and the program's
manifest both ask for long paths. The setting is off by default
(kksimp/ail#3681).

## Decision

The runtime prefixes a path that would be too long, after making it absolute
with `GetFullPathNameW`. A short path is passed as before.

## Consequences

`fs.watch`, `fs.trash` (the shell takes no such prefix), a program's file and
its starting directory keep the limit.

## Rejected alternatives

- A `longPathAware` manifest: works only where the machine's setting is on.
- Prefixing every path: the prefix turns off the system's own reading of `.`,
  `..` and device names, and shows up in errors from other calls.
