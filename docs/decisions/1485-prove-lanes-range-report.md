# 1485. `ail prove --lanes`: what byte ranges bought in lane kernels; `from_list` of literals is constant

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 22 — Tools; 23 — Native
- **Spec rules:** `prove.cmd.3` ([22-tools.md](../spec/22-tools.md)); `std.lane.2` (unchanged)
- **Relates to:** kksimp/ail#1639 item 4, [ADR 1055](1055-contracts-proved-by-interval-facts.md) (`ail prove`), [ADR 1332](1332-std-lane-byte-lanes.md) (`std.lane`, `ail explain --lanes`), #1928 (`ldot4` picks `vpmaddubsw` by byte range, `compiler/mir/laneranges.ail`)

## Context

Since #1928 an `ldot4` (`U8x32.dot4_u8i8`) whose unsigned bytes are provably at most 127 runs as `vpmaddubsw` and
`vpmaddwd` on x86-64 without AVX-VNNI, 3 instructions instead of 8. Nothing showed an agent which kernels got it and,
for those that did not, what stopped the bound. The issue also noted that a nibble mask written
`U8x32.from_list([15, 15, ...])` gave no bound: `from_list` is a call with a loop, so the optimiser never saw the
constant.

## Decision

1. **`ail prove --lanes [--json] FILE`** lowers and optimises FILE as a build does and prints, for each `dot4_u8i8`
   left, the function it ended up in, the largest unsigned byte, what gives that bound (a splat, constant bytes, `&`,
   `>>`, a load, a block parameter, a call...) and the instructions it picks; then `N of M byte dot products narrowed
   by range`. `--json` gives the same rows. It is a mode of `ail prove` because it answers the same question for lanes
   that `ail prove` answers for contracts: what the compiler proved and what it bought.
2. **`T.from_list(xs)` of a lane type with `xs` a list of integer literals, or `[LIT for _ in 0..N]`**, in range and of
   the right count, is lowered as `T.from_words` of the computed words (`compiler/mir/lower_lanelist.ail`). Anything
   else stays the call, which checks its `requires` and traps as before. `AIL_OPT_OFF=lanelist` keeps the call.

## Alternatives rejected

- **A section in plain `ail prove`.** It would lower and optimise every program `ail prove` checks, many times the
  cost of the contract prover, and change its output for programs with no lanes.
- **Extending `ail explain --lanes`.** That report lists lane values that stayed structs (std.lane.13); mixing in
  instruction choices makes both harder to read, and `explain` is about rules, not about a program's proofs.
- **Folding `from_list` in MIR.** By then the list is an allocation and a loop of stores; the AST literal is the
  simple, exact place.

## Consequences

An agent sees why a kernel is fast or slow and which operand to mask. A constant mask can be written as a list.
