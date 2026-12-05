# 0610. A self-host bootstrap harness

- **Status:** Accepted
- **Date:** 2026-10-20
- **Decided by:** AI (delegated, ADR 0076; the designer delegated this batch's decisions on 2026-10-20)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** [native.build.1](../spec/23-native.md)
- **Builds on:** [ADR 0022](0022-staged-self-hosting.md), [ADR 0585](0585-self-compile-survey-tool.md)

## Context

The goal is that the native AIL compiler builds itself (ADR 0022). The
survey tool (ADR 0585) counts what blocks it but cannot tell when it works
or whether the result is right.

## Decision

`tools/self-host/run.sh` ([self-host-harness.md](../design/self-host-harness.md))
runs the standard three-stage bootstrap: Rust-hosted `ail build` makes
stage 1; stage 1 builds the compiler into stage 2; stage 2 builds it into
stage 3. Correct means stage 1, 2 and 3 are byte-identical (the compiler's
output is deterministic) and every `bootstrap/tests/native/run` program
built by the stage-2 compiler matches `ail run` in stdout, exit code and
first trap line (native.build.1). It runs as far as it can and names the
first blocker, so one command shows progress.

## Rejected alternatives

- **Extending the survey tool.** It lowers files one at a time and has no
  notion of an executable; the stages need a different driver.
- **A Rust integration test.** The check is a long pipeline of shell and
  compiler runs, and ADR 0071 asks for a single `run.sh` for what the
  designer runs.
- **Comparing only test programs.** They pass for any correct backend; only
  the fixed point shows the compiler compiles *itself* correctly.

## Amendment 2026-12-04: the short fixed point for seeds

Decided by: AI (delegated, ADR 0076), at the designer's request to cut seed time.

With `SHORT=1` (which `tools/release/seed.sh` sets), stage 1 is built by the checkout's own compiler
(`.native/ail`) with the same arguments as stage 2, and stage 3 is skipped when stage 1 and stage 2 are
byte-identical. Stage 2 is then the very program that built it, so on the same input it writes the same bytes
again: stage 3 can only repeat stage 2. Without `SHORT` the harness is unchanged. `seed.sh` also prints the
elapsed time of each step, builds the targets `SEED_JOBS` at a time (default 1, since one compiler build takes
several GB), and with `--expect FILE` refuses to publish unless every seed matches a hash list built on another
host. Seeds are reproducible: the cloud, Evas-PC (Windows) and the Mac build the same bytes from one commit.

Rejected: reusing a stage 2 from an earlier gate run. It saves one more build, but the seed's compiler would
then come from outside the run that publishes it.
