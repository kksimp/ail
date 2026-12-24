# 1340. The gate fanned out over containers, with one build per head

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, ADR 0076), at the designer's request
- **Topic:** Tools; Gate
- **Extends:** ADR 0842, ADR 0925

## Context

A full cloud gate (`tools/gate/mac-gate.sh`) runs about 50 suite shards on the four cores of one container, and each lane or batch also builds the CLI from the seed (about 2 minutes) and the stage-1 compiler (about 90 seconds). The wall time is the sum of the work divided by four. The suites are independent, so a run can take as many containers as there are shards.

## Decision

`tools/gate/fanout.sh` splits the gate across containers and builds once:

- `build` builds `.native/ail` and the stage-1 compiler (the `selfhost1` check) for the checked-out commit and publishes them to `$GATE_CACHE/SHA/` (default `/mnt/project-files/gate-cache`) with a manifest of the commit, tree, host and sha256 of both artifacts.
- `plan N` balances the suites of `suites.txt` over N shards by the seconds in `tools/gate/weights.txt` (longest first).
- `shard I N`, one per container, verifies the cache (same commit, same tree, same host, no edit under `compiler`, `std`, `tools`, `tests`, `examples` or `docs`, artifacts hash to the manifest), restores it, runs `mac-gate.sh` on that shard's suites with `GATE_PREBUILT_COMPILER` (no second `selfhost1` build), and publishes its result.
- `merge N` checks that every shard published, ran the planned suites, and that the suites are exactly `suites.txt`, repeats the shard-coverage check (now `tools/gate/shardcover.awk`, shared with `mac-gate.sh`) and prints `GATE GREEN (fan-out ...)` or the failures.

A mismatch is an error, never a silent rebuild or a skipped shard. The suites are unchanged; only where they run changes. A fan-out run is the same gate as a single run of `mac-gate.sh` on the same head; the Mac batch and the Windows gate are unchanged.

## Rejected alternatives

- **Shards in one container with more processes:** the container has four cores; more processes only contend.
- **Caching the CLI by hash of the sources alone:** a cache for a commit is simpler to verify and cannot reuse a build of different sources.
- **Skipping the `selfhost1` check in shards:** it is built once in `build`, recorded green in the manifest, and `merge` refuses a cache without it.

## Amendments

- 2026-12-24: a shard that runs `nativex` on x86-64 Linux refuses to start when the ARM64 emulator or its loader is missing. Without them the suite leaves its ARM64 half out and stays green; only `merge` shows the gap, as shards that do not cover their suite.
