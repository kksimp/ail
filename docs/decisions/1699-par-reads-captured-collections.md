# 1699. A written `par for` may call read-only methods on a captured collection

- **Status:** Accepted
- **Date:** 2026-12-22
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 11 — Concurrency
- **Spec rules:** [conc.par.8](../spec/11-concurrency.md), [conc.par.13](../spec/11-concurrency.md), [conc.par.14](../spec/11-concurrency.md)
- **Relates to:** [ADR 1143](1143-split-loops-parallel-head.md), [ADR 1668](1668-par-over-any-list.md)

## Context

The scan of a loop body took every method outside a short list (`len`, `min`, `join` and a few more) as one that may
change its receiver. `res.is_empty()` or `rows[i].sum()` on a captured list put a written `par for` on one thread, with
the reason "the body changes the captured list" (kksimp/ail#2965). In a voice converter that cost 2.4 s instead of 0.9 s.

`ail check` scans the body after bare fields became `self.n`, and the lowering before. So `ail check` warned that a loop
naming a field bare runs in order, and advised to name it bare, while the loop ran on the pool (kksimp/ail#2964). Yet
`self.n` written out did put the loop on one thread, and `ail fmt` writes `self.n` for a bare `n`, so formatting a file
could take its loops off the pool.

## Decision

- **A written `par` trusts the collections' read-only methods** (`get`, `contains`, `slice`, `sum`, `sorted`, `keys`, `dot`
  and so on; `KEEPS` and `KEEPS_LONG` in `compiler/ast/parscan.ail`). One whose cost grows with the collection makes an
  iteration count as heavy, as a call does.
- **`is_empty`** joins the constant-time list that every loop uses.
- **`self.n` in a written `par for` means what a bare `n` does there.** The lowering writes the body with bare names
  (`syntax.bare_fields`, the reverse of the pass of trait.method.6) before it plans the chunks, and `ail check` scans
  `self.n` as the name `n`. A field a local hides, and a `self.n` alone as a constructor's argument (where a bare name
  would set the field it names), stay as they are: such a loop runs in order and the build says so.

The judge (conc.par.5) still decides whether iterations are independent: it knows what a user's own method of the same
name does. The scan only says what a chunk can take.

## Consequences

- Loops written `par` that ran in order now use the pool. Results are the same.
- A loop the compiler chose still runs in order when it names `self.n`, and on the pool when it names `n`. To treat
  both alike is a follow-up that needs its own timings: every formatted method would gain parallel loops.

## Rejected alternatives

- **A list of the methods that change a collection.** A method forgotten there would let a chunk change a shared list. A
  method forgotten in a list of read-only ones only keeps a loop in order.
- **The same for loops the compiler chose.** Each such loop pays a region test, and their price rules (conc.par.14) were
  measured without these methods.
