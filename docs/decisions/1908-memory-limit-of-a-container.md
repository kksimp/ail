# 1908. `os.memory_limit()` tells a program its container's limit

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** standard library, std.os
- **Spec rules:** std.os.11 ([17-std](../spec/17-std.md))

## Context

`os.memory()` is the machine's memory (std.os.8). A server that sizes a cache
from it in a 2 GB container on a 64 GB host is killed by the kernel
(kksimp/ail#3144).

## Decision

A new function, `os.memory_limit()`, 0 when nothing limits the program.

## Rejected alternatives

- Making `os.memory()` the smaller of the two: its rule says the machine's, and
  programs report it as that.
- An optional `int?`: 0 is how `std.os` says "not given".
