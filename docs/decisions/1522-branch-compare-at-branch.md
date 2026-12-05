# 1522. Recompute a branch's comparison at the branch

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** native code generation
- **Spec rules:** native.branch.1

## Context

The x86-64 and arm64 generators fuse a comparison into the branch that reads it (`cmp` + `jcc`, `cmp` +
`b.cond`) only when the comparison is the last instruction of the block and the branch is its only use.
Otherwise the comparison is kept as a `bool`: `setcc`, a zero extension, often a spill across a call, and a
`test` at each branch. ADR 1518's peeled leaf tests produce exactly that shape (one test read by the
branches before two calls), and so do `if`/`elif` chains that reuse a condition, `x < 0` tested before and
after a loop (`rt.write_int`), and loop exits whose comparison is followed by other instructions.

## Options considered

### Option A — copy the comparison to the end of each branch's block (chosen)
A pass on the function the generator is about to allocate (`compiler/mir/rematcmp.ail`, after
`hold_consts`): each branch on `eq ne lt le gt ge` that would not fuse gets its own copy; the original is
dropped when nothing else reads it.
- **Pros:** both targets at once, one call line in each generator; the operands already dominate the
  branch; no change to the allocator or the generators' fusion.
- **Cons:** the operands live to the branch instead of the `bool` (one register for one); the copy is an
  instruction where the original stays for another use.

### Option B — teach each generator to fuse a multi-use comparison
- **Pros:** no MIR change.
- **Cons:** the same logic twice (x86-64, arm64), and the generator must still keep the operands live,
  which the allocator decides before the generator runs.

### Option C — a flags-register value in the allocator
- **Pros:** no recomputation at all when nothing clobbers the flags.
- **Cons:** a new register class on both targets for a two-instruction gain; calls clobber flags anyway.

## Decision

A branch on an integer comparison that would not fuse recomputes the comparison at the end of its block
(native.branch.1). `AIL_OPT_OFF=rematcmp` turns it off. Float comparisons are left alone.

## Rationale

Speed (ADR 1077 criterion 3) at no cost to the higher criteria: results, traps and trap stacks are
unchanged, and the pass is 50 lines in its own file. Callgrind, x86-64, against main with ADR 1518:
binarytrees -5.2% instructions (667 M -> 633 M at depth 16), fasta -6.6%, wordfreq -4.9%; the other
perfbench programs within 0.2%, except gcchurn and gcints +0.4% from one alignment `nop` that moved into
`rt.write_int`'s digit loop (callgrind counts it; it costs no cycle).

## Consequences

- Peeled tests (ADR 1518) cost a compare and a jump at each call site.
- Float comparisons (`feq`, `flt`, ...) are not copied: their fused forms differ between the targets
  (unordered results), and no measured program needs it.

## Rejected alternatives

- B: the fusion logic would be written twice and still needs the operands kept live.
- C: a flags register class costs both allocators for a two-instruction gain.
