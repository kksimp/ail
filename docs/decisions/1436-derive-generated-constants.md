# 1436. A derive generator may write a top-level constant

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), requested by the designer through the coordinator
- **Topic:** 15 — Compile-time execution
- **Rules:** amends `ct.gen.1`. No new syntax
- **Issue:** #1805 (ail-llm: typed generation, an automaton as `bytes` built at compile time)
- **Amends:** [0228](0228-generated-code-is-visible-hir.md), [0307](0307-generated-associated-functions.md)

## Context

ct.gen.1 let a generator's text hold methods of the `impl` and associated functions `fn T.name`. ail-llm wants the
JSON automaton of a type as a `bytes` table built by the compiler once, not at every program start. Two questions:
may a generator's output hold a top-level constant, and does the 100 million step limit apply per `impl` or per program?

## Decision

1. **Yes.** Generated text may also hold module constants `NAME := value`. It is spliced at the top level beside the
   associated functions, so it is an ordinary constant (`ct.const.1`): computed at compile time once, checked by every
   rule of a hand-written one (compile-time-safe calls, `ct.const.2`), visible to the methods that read it. No new syntax
   and no new kind of text: the one added case is a line `Ident :=` at the top level of the generated tokens.
   A name already declared is the existing duplicate-declaration error, reported at the `impl` (`ct.gen.3`), so a generator
   names its constants after the type (`PAIR_TABLE`).
2. **The step limit is per constant, not per `impl` or per program** (ADR 0742: 100,000,000 statements for each constant,
   counted for the outermost one). A generated constant is counted like a hand-written one. The generator's own run, which
   builds the text, is not counted yet (ADR 0742 says so); it runs once per deriving `impl`, so when it is counted the
   natural unit is one generator call. A program with several derives does not share one budget.

## Rejected alternatives

- **A marker line or new syntax in the generator's output** to separate constants: the first token of a top-level line
  already tells them apart.
- **Constants only through a method (`fn T.table() bytes` building the bytes):** rebuilds at every program start unless
  the compiler hoists it, which is what the request avoids.
- **A per-program step budget shared by all derives:** one large derive would starve the rest, and the unit that fails
  (one constant) is the one the diagnostic can name.
