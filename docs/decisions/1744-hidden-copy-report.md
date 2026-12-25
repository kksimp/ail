# 1744. Report the copies nobody wrote

- **Status:** Accepted
- **Date:** 2026-12-24
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Tools
- **Spec rules:** tool.perf.7, tool.perf.8

## Context

Values are independent ([own.val.1](../spec/07-ownership.md)) and a copy is never written
([own.copy.1](../spec/07-ownership.md)), so `mut ws := s.items` inside a loop copies a list on every pass and
nothing in the source says so. In one week six speed fixes in the standard library and the compiler were such
copies (a scene copied once a frame, a list of runs copied once a pass), each found with a profiler. A reader,
human or model, cannot find them by reading.

## Options considered

### Option A — a report from the optimized program (chosen)
- **Pros:** no change to the language; it prints only the copies the compiler really makes, so it never asks
  for a change the compiler already makes for itself; the list shrinks as the compiler improves.
- **Cons:** a copy has no source position in the compiler, so the line is found from the source text or from
  the nearest instruction that has one.

### Option B — a checker warning
- **Pros:** shown on every `ail check`.
- **Cons:** the checker does not know which copies the lowering avoids, so it would warn about code that
  costs nothing; a warning on correct, idiomatic code teaches the wrong habit.

### Option C — an explicit copy in the source
- **Pros:** every copy is visible where it is made.
- **Cons:** changes the language and contradicts own.copy.1, a decision of the designer.

## Decision

`ail perf --explain FN FILE` lists the copies `FN` makes, under the loop each is in (tool.perf.7).
`ail build --copies FILE` prints one line for every copy of the program: file, line, type, once a call or on
every pass of which loop, what the copy is for, and how to avoid it; `--copies-all` keeps the standard
library's functions (tool.perf.8). Neither is an error or a warning, and a plain build prints nothing new.

## Rationale

AI understanding first: one line that names the file, the line and the fix can be acted on with no other
context. The report reads the program after the optimizer, so what it says is what runs.

## Consequences

- A slow loop can be checked for copies in seconds, by anyone, with no profiler.
- The line is the statement where the source names it, else the nearest line the executable records, else the
  line of the function.
- The advice is by the kind of use (bound, passed, stored, returned), not by the program.
- Follow-up: give copies a position of their own in the lowering, so no line is guessed.

## Rejected alternatives

- **Checker warning:** it cannot see which copies the lowering avoids, so it would be noise.
- **Explicit copies in the source:** a language change against own.copy.1.
- **A new command:** the two existing ones (`perf --explain` for one function, `build` for a program) already
  lower the program; an option of each is less to learn.
