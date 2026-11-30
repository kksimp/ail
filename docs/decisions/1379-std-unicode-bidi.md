# 1379. `std.unicode` gets the Unicode Bidirectional Algorithm

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md))
- **Topic:** 17 — Standard library
- **Spec rules:** std.unicode.13-18 ([std-unicode](../spec/std-unicode.md))
- **Builds on:** [ADR 1256](1256-std-unicode.md) and [ADR 1296](1296-std-unicode-layout.md), whose module and generator this extends.

## Context

`std.unicode` has normal forms, case folding, graphemes, width, line and word breaking, and nothing for mixed
left-to-right and right-to-left text (issue #1749). A program that lays out Arabic or Hebrew beside Latin text (the
browser is the first) must reimplement UAX #9 and its data tables. Python has `python-bidi` and ICU's `ubidi`, Go
`golang.org/x/text/unicode/bidi`, Rust `unicode-bidi`, Swift and the platforms' text systems their own.

## Options considered

### Option A — the algorithm in `std.unicode`, one line at a time (chosen)
- **Pros:** one module and one generator; no registration work; the same tables style as the other algorithms; the
  conformance files test levels and visual order directly.
- **Cons:** the functions take a whole line; a caller that wraps lines breaks them first.

### Option B — a new module `std.bidi`
- **Pros:** a name that says what it is.
- **Cons:** another module to register in the loader, checker and docs, for six functions that share the Unicode
  data and the `unicode.` prefix the issue already used.

### Option C — only `bidi_class` and the data
- **Pros:** the smallest change.
- **Cons:** leaves every caller to write rules X1 to L2, the part that is hard to get right.

## Decision

Option A. Six additions to `std.unicode`: `bidi_class`, `bidi_mirror`, `bidi_direction`, `bidi_levels`,
`bidi_order`, `bidi_runs`, and the types `BidiDir` (`Ltr`, `Rtl`, `Auto`) and `BidiRun`.

- **Levels (std.unicode.16).** Rules P1 to P3, X1 to X10, W1 to W7, N0 to N2, I1, I2 and L1, on a string taken as one
  line (a paragraph separator ends a paragraph and the next starts another). A character removed by X9 has level
  -1, so the list has one entry per character, and the caller can tell the controls from the text.
- **Order (std.unicode.17).** Rule L2 on levels, so a caller that has its own line breaking passes the levels of one
  line. Characters with level -1 are left out, as in the conformance files.
- **Runs (std.unicode.18)** are the maximal runs of one level, the unit a renderer shapes and draws.
- **Not applied:** L3 (combining marks) and the glyph-level parts of L4; `bidi_mirror` gives the `BidiMirroring.txt`
  pair.
- **Data.** `tools/native/gen_unicode_text.py` writes the Bidi_Class runs (`DerivedBidiClass.txt`, with its
  `@missing` defaults), the paired brackets and the mirroring pairs into the generated block of
  `std/unicode/unicode.ail`; the files are pinned by hash in `tools/native/unicode-text/run.sh`.
- **Tests.** `tests/cases/std_unicode_bidi.ail` runs a sample of `BidiTest.txt` (each line in the directions it lists)
  and of `BidiCharacterTest.txt` (its examples whole, the rest every 90th line);
  `tools/native/unicode-text/bidi_conformance.ail` runs both files whole.

## Rationale

AI understanding first: the functions are total and pure and a level list is plain data a program can check.
Readability: names follow the other `std.unicode` functions. Speed and tokens do not separate the options.

## Rejected alternatives

Option B and C above. Also a paragraph-and-line object (`ubidi`'s style): a state-holding type for one
pass over a list of ints does not earn its API.
