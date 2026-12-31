# ADR 1897: A program may have 65,535 files, generated code included

- **Status:** Accepted
- **Date:** 2026-12-30
- **Decided by:** AI (delegated, ADR 0076)
- **Spec rules:** [mod.unit.8](../spec/12-modules.md) (new)

## Context

The compiler gives each file of a program a block of 1,048,576 line numbers, so that one number says the file and the
line, and what is written from line 1,073,741,824 on is the prelude. That left 1,023 blocks. The loader counted the files
and refused one more, but the code that a derive generator writes for an `impl` takes a block too and was not counted.
Past the last block it was taken for the prelude's: the names of its own module were unknown (`expr.name.1`), at an `impl`
that was right. A game of 600 files with 400 derived `impl`s reached it. No wrong value was found in a program that built.

## Decision

The prelude begins at line 68,719,476,736, which leaves 65,535 blocks. The number is one constant, `ast.PRELUDE_LINE`; it
stood in about 35 places. The loader counts files, generated texts and manifests together, and past the limit the error
gives the count of each. A file with more lines than a block is refused as well: its last lines would be the next file's.

## Rejected alternatives

- **Only count the generated code.** The game would have had a clear message and no way to build.
- **Smaller blocks.** A block of 65,536 lines leaves the prelude where it is, but a table or a generated file can be longer.
- **Blocks as long as their files.** Many more would fit, but the file of a line could no longer be computed, and a file
  that grows by a line would move every one after it.

## Consequences

- Checking the compiler takes the same time as before; positions were 64-bit numbers already.
- Messages do not change: they give the line in its own file.
- The gate suite `limits` checks and runs a program of 1,026 blocks.
- `ail api --ast --program` gives the prelude lines from 68,719,476,737 on; that number is visible to tools that read it.
- This change also contains a security fix; details follow once a seed with it is out.
