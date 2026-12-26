# 1790. A gate suite that counts parallel loops, vector loops and copies

- **Status:** Accepted
- **Date:** 2026-12-25
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Tools; Gate

## Context

Every gate suite compares answers. A change that keeps every answer right and makes programs slower passes them all.
Two happened in one week while compiler fixes were being written:

- A new method in the compiler had the name of a free function. A bare call found the method, and every `par for`
  over a list was turned down as "not a local" and ran in order. The build printed a warning for each loop, and no
  suite reads those.
- A fix that adds a copy also made it where none was needed. One game's frame went from microseconds to about 300 ms.

Timing suites would find such a change, but not on a busy or shared machine, and they do not say where it is.

## Decision

- `ail build --counts FILE` prints how many loops run in parallel, how many work on several elements at a time and how
  many places copy a value with parts of its own, with a line per function (gate.counts.1). It stops before code
  generation, so it takes about as long as a check, and the numbers are the same on every host.
- The suite `counts` compares 39 programs with `tests/counts/expected.txt` (gate.counts.2-3): nine of the benchmark
  programs, twelve examples and eighteen tests of std modules that use most of the parallel and vector loops and the
  copies in std. A worse number is red until the file is written again in the same change, so a slower program is a
  decision that shows in the diff. A better number is a note.
- One line per program and number: two changes that move different numbers merge without a conflict.
- The suite is in `suites.txt` for the three hosts and in `hostfree.txt`. It is not in the Mac's final list, because its
  answer does not depend on the host.
- The `examples` suite now also runs the `@test`s of the examples. Nothing ran them, and two had been failing since whole
  numbers in JSON text lost their `.0`.

## Rejected alternatives

- **Comparing times.** A time moves by 10 to 50 percent on a machine that does something else, so the limit would have to
  let through a loop that runs in order on a small input.
- **Counting `copy.` calls in the executable's code.** It needs a disassembler on each host and gives other numbers for
  ARM64 and x86-64.
- **One total for all programs.** A gain in one program would hide a loss in another.
- **Making a better number red too.** It would keep the file exact, but a change that only helps would need a second
  step to pass.
- **A line per function in the file.** It would name the place of a new copy at once, but every new helper in std would
  change many lines. The report names the functions; the same command on the older compiler gives the list to compare.

## Limits

A count is of places in the code, not of how often they run. A copy that moves into a hot loop, or a loop whose lanes
get slower, does not change a number. The benchmarks stay the measure of speed.
