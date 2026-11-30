# 1395. The edit oracle follows edits into the program's own modules and makes kernel-sized inputs from `requires`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 19 — Testing
- **Builds on:** [ADR 1189](1189-edit-oracle.md) (the edit oracle)

## Context

Issue #1803. The oracle of ADR 1189 compared only the free functions of the one file that `ail test` was
run on, and only when that file itself differed from `HEAD`. A kernel edit lives in a module
(`llm/dot.ail`) that the program imports, so an edit there got no oracle. Where it did run, its inputs were
the generator of a property test: lists of a few dozen elements, with lengths that rarely satisfy a
kernel's `requires a.len() % 64 == 0`, and a float result was compared as text of the printed value.

## Decision

1. **Modules followed (test.oracle.7).** When a `.ail` file in a subdirectory of the run file's directory
   differs from `HEAD`, the functions of that module that the edit reaches (`ail ask --affected`) are
   compared as the file's own functions are: `pub`, same header in both versions, a result, no effects, only
   generated parameter types. The two versions are built from a driver that does `use MODULE` in git's copy
   of the package and in the working tree.
2. **Inputs from `requires` (test.oracle.8).** The parameters `int`, `float`, `bool`, `str`, `List[float]`,
   `List[int]` and `bytes` are generated. Lengths come from a table of kernel sizes (0 to 8,960, which includes
   the multiples of 64) cut to what the `requires` lines say: `A.len() == B.len()` ties lengths,
   `A.len() % N == 0`, `A.len() >= N`, `<=`, `==`, and `n <= A.len()` or `n >= 0` for an `int`. Every `requires`
   is also checked on the inputs made, and a case that fails one is skipped, so a condition the generator
   did not understand costs cases and never a wrong call. The inputs are made by a small generator inside the
   driver from the seed and the case number, so a list of thousands of elements never goes through the
   command line, and both versions get the same numbers.
3. **Floats by bits (test.oracle.9).** Outcomes are compared as text. A float prints as the shortest text that
   reads back the same, `-0.0` and `nan` included, so equal text is equal bits. A float list in the
   inputs contains `-0.0` now and then.

## Consequences

- An edit that reorders a float sum or changes a kernel's last bit is reported, with the first input it
  differs on (the lengths and the first three elements) and the number of inputs that differ.
- The report lines and the exit status are those of test.oracle.5; `--no-oracle` and the other switches of
  test.oracle.6 apply. `--against OLD` still compares the one file; modules are followed against `HEAD`.
- A list input is not shrunk: it is already reported with the smallest length the table reached first.

## Rejected alternatives

- **Pass the inputs on the command line, as the file oracle does.** A list of 8,960 floats is 180 KB of text,
  past the length of one argument on Linux.
- **Solve the `requires` with a solver.** Large, and the cases it would add are those the skip already covers.
- **Compare floats with a tolerance.** The point of the oracle is to say that an edit changed the bits.
