# 1906. Two `ail test` runs at once don't meet

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 20 — Testing
- **Spec rules:** `mod.unit.1`, `std.random.3`

## Context

Two `ail test` runs at the same time on one package failed now and then, and once gave a wrong verdict (Ail-Edit's
report). Two causes:

1. `ail test` writes a copy of the file under test beside it, `.ail-test-...ail`, or copies the whole directory. Another
   run read that copy as one more file of the module: "declared more than once".
2. Both runs made the same names. A name held the time in milliseconds and a number of `std.random`, and that generator
   started from the same millisecond: of 400 programs started together, 88 drew another one's number. The runs then wrote
   and removed each other's files: "can't write", or `no such test` from the other run's program.

## Decision

- **A file whose name starts with `.` is part of no module.** It is read only when a command names it. Editors write such
  files too (`.#main.ail`).
- **`std.random` with no seed starts from the system's random source**, and from the clock only where there is none. With
  `seed` or `--seed` nothing changes, and `--record` still writes the seed it ran with.
- `ail test`, `ail api --diff` and `ail merge` name their temporary files with `crypto.random_bytes`, so a seeded run is safe
  too, and `ail test` leaves other runs' files out when it copies a directory.

## Rejected alternatives

- **Copies in the system's temporary directory.** Relative imports and `dep ... path ../x` lines would not resolve there.
- **Only the reserved prefix `.ail-test-` outside a module.** An editor's hidden copy breaks a build in the same way.
- **The process number beside the clock.** Numbers repeat in containers, where each program can be number 1.
