# 1679. `bytes.concat(parts)`: a `List[bytes]` joined with one copy

- **Status:** Accepted
- **Date:** 2026-12-19 (landed; recorded after the fact on 2026-12-22)
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 04 — Types; bytes
- **Spec rules:** type.bytes.13 ([04-types.md](../spec/04-types.md))
- **Landed in:** #2743 (chain175, #2828)

## Context

One `bytes` from many parts took two copies: `push_bytes` into a `List[u8]`, then `bytes.from_list`, which copies again; `+` in a
loop is quadratic. In Ail-LLM each task prepares a part of a prompt's activations and one thread joins them: about 3% of
the time of a 396-token prompt on 4 threads, all of it while the other workers wait (kksimp/ail#2741).

## Decision

`bytes.concat(parts)` sums the lengths, makes one `bytes` and copies each part once. An empty list gives empty bytes. It is an
associated function beside `from_list` and `zeros`, lowered to a runtime function, so every target shares it.

The issue estimated that one copy would halve the join. The pull request reports the same results as before and no
timing.

## Rejected alternatives

None are recorded. The issue names two that were not built: a method on the list (`parts.join_bytes()`), with no reason
given, and a copy split across the pool for large totals, as something a runtime function could still do later.
