# 1362. `fs.glob`: a trailing `/` matches directories only; `*` goes through a link to a directory

- **Status:** Accepted
- **Date:** 2026-11-29
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 Standard library
- **Spec rules:** [std.fs.9](../spec/17-std.md)
- **Amends:** [ADR 0281](0281-std-fs-walk-glob-metadata.md)

## Context

A comparison of `fs.glob` with Python's `glob.glob(pattern, recursive=True)` and the shell on one tree (hidden names,
names with spaces and non-ASCII letters, a link to a directory, a link to a file, a dangling link) found two results
that neither gives:

| Pattern | Before | Python and the shell |
|---|---|---|
| `t/*/` | every entry of `t`, files included | the directories of `t` |
| `t/**/` | every file and directory below `t` | the directories below `t` |
| `t/*/2.txt`, `t/link` a link to `t/a` | `t/a/2.txt` | `t/a/2.txt`, `t/link/2.txt` |
| `t/link/*` | the entries of `t/a`, as `t/link/NAME` | the same |

`std.fs.9` said nothing about a trailing separator, and the empty last component was dropped, so `src/*/` meant
`src/*`: a program listing sub-directories got the files too, with no error. A literal component already went
through a link to a directory (`t/link/*`), and a wildcard one did not, so `t/*/2.txt` and `t/link/2.txt` disagreed
about the same file.

## Decision

1. A pattern that ends in a separator matches directories only, links to a directory included. The paths are
   returned without the trailing separator, as before (`fs.glob("t/")` is `["t"]`).
2. A component with `*` or `?` that is followed by another component goes through a link to a directory, as a
   literal component does.
3. `**` does not go through a link to a directory, as before and as `fs.walk` (`std.fs.8`): a link that points to
   one of its own parents would otherwise never end. Python's `glob` follows them; bash's `globstar` does not.

## Consequences

- `fs.glob("src/*/")` is the sub-directories of `src`. A program that relied on the trailing `/` being ignored gets
  fewer paths; none was found in this repository or its corpus.
- `tests/cases/std_fs_glob_dirs.ail` checks both against the output of Python's `glob` on the same tree.
- One runtime file changes (`compiler/rt/native/glob.ail`), the same code on the three systems.

## Rejected alternatives

- **Keep ignoring the trailing separator:** no tool an agent knows does, and the wrong result is silent.
- **Return the paths with the trailing separator**, as Python does: `fs.glob("t/")` already returned `t`, and a
  path that ends in a separator joins and compares differently from every other path `std.fs` returns.
- **Follow links under `**` too**, as Python does: a link to a parent makes the walk endless, and `fs.walk` and
  `fs.scan` already list a link without following it.
- **Character classes `[abc]`** (Python and the shell have them, `fs.glob` does not): a new piece of pattern
  syntax, which would change what `[` means in existing patterns; left as it is, and `path.match` has classes.
