# 1779. The copy report reads each copy before calls are put inline

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Tools
- **Spec rules:** tool.perf.7, tool.perf.8
- **Amends:** [ADR 1744](1744-hidden-copy-report.md)

## Context

The report of ADR 1744 finds the line and the purpose of a copy in the optimized function: the nearest
instruction with a line, and the first use of the copied value. Once the call a copy is passed to is put inline,
the nearest lines belong to the callee, so the report took the copy for the callee's and left it out; the use is
a load, so the purpose read "stored in a list or a struct". A struct copied on every pass for an argument
taken before its call (ADR 0131) printed `no copies` while the program spent 276 ms a frame in it.

## Options considered

### Option A — notes written when the function is lowered (chosen)
- **Pros:** at that moment every instruction around the copy is the function's own and the call is still a
  call, so line and purpose are exact; the report still lists only copies that survive optimization.
- **Cons:** one list per function (`Func.notes`); the inliner carries the notes; a pass that builds a function
  anew may drop them, and the report then falls back to the nearest line.

### Option B — a site on every copy instruction
- **Pros:** no side list.
- **Cons:** a site on a call means a stack check and a frame in a trap's trace; the purpose is still lost.

### Option C — report from the unoptimized program
- **Pros:** simplest.
- **Cons:** it would list copies the compiler removes, which ADR 1744 rejected.

## Decision

When a function is complete the lowering notes, for each copy in it, the value, the line (that of the next
instruction with one, the call the copy is passed to) and what it is for. A copy taken for an argument before
its call is noted as such where it is made. Putting a call inline brings the callee's notes along under the
callee's name, so the report leaves them to that function; the parts of a struct's copy take the struct's note.
The report uses a note when the copy has one.

## Rationale

AI understanding: a report that says `no copies` for the costliest line of a program misleads more than no
report. The cost is one scan of each function's instructions while lowering.

## Consequences

- `ail build --copies` and `ail perf --explain` list more copies and name the line of the call.
- A hidden variable is no longer printed as ``bound to `~o7` ``.
- Over the 1,300 programs of `examples` and `tests/native/run` the old and new reports were compared (PR text).

## Rejected alternatives

Options B and C above.
