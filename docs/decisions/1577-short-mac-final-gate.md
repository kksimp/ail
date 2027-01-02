# 1577. A short final gate on the Mac after the full gates on Linux and Windows

- **Status:** Accepted (amended by [1658](1658-mac-gate-short-by-default.md): the default on macOS, and the Mac's limits; by [1959](1959-a-release-is-compared-with-the-one-before.md): what a tag needs)
- **Date:** 2026-12-13
- **Decided by:** Designer (2026-12-13: "yes do the 2nd", "go ahead and apply it to this current gate", "favor eva's pc when possible", "use the linux vm on my network for what eva's pc can't cover if it's small stuff")
- **Topic:** Tools; Gate
- **Amends:** [ADR 0842](0842-mac-first-gate.md); extends [ADR 1340](1340-gate-fanout.md)

## Context

The full gate on the Mac is the slowest step of every chain. It runs under caps that keep it out of the designer's own
model runs and stop it from taking the Mac down (under 4.5 GB, one job, at most four workers), and the designer is rarely
there to log the Mac back in. The same suites run faster on Evas-PC (WSL2 and Windows) and in cloud containers. About
half of the suite time checks the front end and text tools (`spec`, `api_card`, `corpus`, `fmt`, `golden`, ...), whose
answer is the same on every host that built the same sources ([ADR 1097](1097-faster-gates.md)).

## Decision

- **The full `suites.txt` runs off the Mac first**, on the chain's head: Linux on Evas-PC under WSL2 (inside
  `unshare -n`), small gaps on the `ail-linux` VM, and `tools/gate/fanout.sh` in the cloud only for what those can't
  cover; and the full `win-gate.ps1` on Windows (Evas-PC, else `ail-win`).
- **The Mac runs `tools/gate/mac-gate.sh --final`**: the suites of `tools/gate/mac-final.txt`, the ones that build and
  run programs on macOS and ARM64 (`cases`, `nativex`, `examples`, `std`, `crypto`, `net`, `sched`, `par_cores`,
  `ffi_abi`, `native_matrix`, `parity`, ...) and the `selfhost1` build. Every shard of a sharded suite is listed, so the
  shard-cover check still runs. The verdict reads `GATE GREEN (FINAL: ...)`.
- A chain merges when all three are green on the same head. The integrator records the three verdicts in the chain PR.
- A tagged release (0.3 and later) and a GitHub release still run the full gate on the Mac, and the comparison
  with the release before it (`tools/fuzz/old-new/run.sh`, [ADR 1959](1959-a-release-is-compared-with-the-one-before.md)).
  Seeds from `main` follow
  the chain rule; their fixed-point check (ADR 0855) is unchanged.
- The Mac caps stay as they are.

About 42% of the full suite seconds run on the Mac (weights in `tools/gate/weights.txt`).

## Consequences

- ARM64 runs of the spec fences, corpus programs and tool goldens are no longer checked per chain on the Mac; the
  ARM64 code paths they exercise are covered by `cases`, `nativex`, `examples` and `native_matrix`, and by the full Mac
  gate at each tag.
- A suite added to `suites.txt` that runs programs must be added to `mac-final.txt` too; `--final` refuses a name that
  `suites.txt` lacks.

## Rejected alternatives

- **Loosen the Mac caps when the designer is away:** the caps exist because heavier runs have crashed the Mac, and
  nobody is there to log it back in.
- **Drop the Mac from the gate:** ARM64 macOS is a first-class target and the Mac found bugs no Linux run did (ADR 0842).
- **Mac runs only `--changed` suites:** the partial list follows paths, not hosts; a backend change would still pull
  every suite onto the Mac.
