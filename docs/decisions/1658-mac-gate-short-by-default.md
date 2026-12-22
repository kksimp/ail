# 1658. The Mac gate is short by default

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** Designer (the short list by default, no full gate only because gate files changed, and the limits; 2026-12-19); the file-by-file rules are AI (delegated, ADR 0076)
- **Topic:** Tools; Gate
- **Amends:** [ADR 1577](1577-short-mac-final-gate.md)

## Context

[ADR 1577](1577-short-mac-final-gate.md) gave the Mac a short final list, but only when asked with `--final`.
`mac-gate.sh --changed` still ran every suite when any file in `tools/gate/` changed. The run of 2026-12-20 took 100
minutes on the Mac for that reason: the diff's only gate file was `nativex.ail`, which one suite reads. The limits
the designer chose for his Mac were typed on each command line, and the script's own defaults were older and tighter.

## Decision

- **With no arguments, `mac-gate.sh` on macOS runs the final list.** `--full` runs every suite; a tag or a GitHub release
  uses it on the Mac. On other hosts no arguments still means every suite.
- **`--changed` sorts the gate's files by what a mistake in them can do** (`changed-suites.sh`):
  - the runner, the suite lists, the picker and the verdict checks (`mac-gate.sh`, `gate.ail`, `suites.txt`,
    `mac-final.txt`, `changed-suites.sh`, `shardcover.awk`, `hostfree.txt`) could hide a failure of any suite: `FULL`;
  - a file that one suite reads (`nativex.ail`, `spec.ail`, `pe.ail`, ...) adds that suite;
  - a script that no suite reads (batch tools, fan-out, the Windows gate, worker count) adds nothing;
  - a new file in `tools/gate/` is `FULL` until it has a line.
- **On the Mac, `--changed` never runs more than the final list.** `FULL` there means the final list. A partial list
  leaves out the suites that are not in the final list and prints their names, because Linux and Windows run them.
- A change under `compiler/rt`, `compiler/mir` or a backend adds `checkfuzz`, and `checkfuzz` joins the final list: it
  found the compiler crash of the first `native.flat.1` version (#2831), which `--changed` had left out.
- **Defaults on macOS** (`gate-width.sh`): 512 MB a job, 1 GB kept free, at most 8 workers, no total cap, new starts held at
  load 12 or for 30 seconds after swap grows by 64 MB. Other hosts keep theirs. The environment still wins.
- The 10 GB free-disk floor and the wait for other work on the Mac stay with the booking a run is started under
  (`tools/macshare`), not in this script.
- `tools/gate/test-select.sh` tests all of this without building anything. The `docs` suite runs it on Linux and macOS.

## Consequences

- A green Mac run says nothing about the suites it left out. As in ADR 1577, a merge needs the full suites green on the
  same head on Linux and Windows.
- `./ail selftest` and `tools/verify.sh` on a Mac run the short list too, since both call `mac-gate.sh` with no arguments.

## Rejected alternatives

- **Drop `FULL` for every gate file:** a broken runner or suite list can report green for suites that did not run.
- **Keep the full gate on the Mac for those files:** the suites it adds give the same answer on Linux, where they run anyway.
- **Use the Mac's limits on every host:** `ail-linux` has 9 GB and cloud containers have been killed for memory with fewer jobs.
