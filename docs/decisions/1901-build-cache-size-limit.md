# 1901. The build cache also has a size limit

- **Status:** Accepted
- **Date:** 2026-12-31
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** native.build.5 ([23-native](../spec/23-native.md))
- **Amends:** [ADR 0655](0655-build-cache.md)

## Context

The cache kept the 64 most recently used executables, whatever their size. A small program is under a megabyte, but
a build of the AIL compiler is about 40 MB, so a machine where compilers are built often
held 2.6 GB of cache. A build that was killed also left its temporary file there for good.

## Decision

- The cache keeps the 64 most recently used entries **up to 1 GiB in all**. An entry that would go past the limit
  is dropped, and a smaller, older one that still fits stays.
- An entry used in the last hour is not dropped for its size, and neither is the one just stored. `ail run` finds the
  executable first and starts it a moment later, so a parallel `ail` must not remove it in between.
- Storing an entry also removes the cache's temporary files that are over a day old. Files with other names are left alone.

Dropping an entry only costs a rebuild. A program that is running goes on: Linux and macOS keep a removed
file until it ends, and Windows refuses to remove it.

## Rejected alternatives

- **A setting for the limit.** Nobody has needed another number, and `AIL_CACHE_DIR` already moves the cache.
- **A command that empties the cache.** Deleting the directory does that, and it would not stop the growth.
- **A smaller count.** It would drop small programs that take no room, to bound a few large ones.
- **The hour for the count too.** A test run stores over a thousand programs in an hour; they must keep going.
