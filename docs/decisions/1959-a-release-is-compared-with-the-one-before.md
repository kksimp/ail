# 1959. A release is compared with the version before it, in full, before its freeze

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** Tools; Gate
- **Amends:** [ADR 1577](1577-short-mac-final-gate.md) (what a tag needs)

## Context

Each compiler repair comes with a test of its own form, and the gate runs the tests there are. A repair that is right for
its form can still change what a neighbouring form does. During 0.4.0 several repairs did that: the program built and ran
in 0.3.1, and ended worse or was refused in the release candidate. No suite had the form. Running the old compiler and
the new one over the same few thousand programs found them in an evening.

## Decision

- **`tools/fuzz/old-new/run.sh TAG` runs in full (`SAMPLE` unset) against the last release's tag before a release is
  frozen, and must print `OLD-NEW GREEN`.** It runs random programs against models in Python, then `tests/native/run` and
  three tables of small programs (handled errors, references in collections, conversions) with both compilers.
- **A difference that is meant goes on the list with its rule**: a line `NAME  reason` in `expected.txt`, the reason naming
  the spec rule or ADR that asks for the new ending. Any other difference is a fault of the release.
- **The list is emptied after each release**, because the next one is compared with a compiler that has the change.
- **One Linux host is enough**: a development container, Evas-PC under WSL2, or the `ail-linux` VM. It takes about two
  hours on four cores and needs Git, Python 3 and the network for the old release's seed. It is not part of
  `suites.txt`: a chain runs a sample (`SAMPLE=10`) when it changes the checker or the lowering.
- After a repair to a frozen head, only the programs that differed and the models run again.

## Consequences

- A release's freeze takes up to two hours longer on a machine that is otherwise free.
- A new kind of place or value is added as a row or column of `tables.py`, and then meets every other one.
- Differences between hosts are not looked for here: the gates on macOS and Windows do that.

## Rejected alternatives

- **Turn every combination into a test in `tests/`:** about 4,900 programs, most of which will never differ, in each gate.
- **Compare only the test programs:** they have the forms somebody thought of. Most of the faults were in the tables.
- **Run it in every chain:** two hours for each batch, when a sample finds a broad change.
