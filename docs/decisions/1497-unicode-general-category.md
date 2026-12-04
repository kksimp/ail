# 1497. `std.unicode` general category and the class predicates

- **Status:** Accepted
- **Date:** 2026-12-04
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); issue #2215; not syntax
- **Topic:** 17 — Standard library
- **Spec rules:** [std.unicode.20, std.unicode.21](../spec/std-unicode.md)
- **Extends:** [ADR 1256](1256-std-unicode.md), [ADR 1379](1379-std-unicode-bidi.md)

## Context

Tokenizers and lexers class characters by General_Category (`\p{L}`, `\p{N}`, ...): the pre-tokenizer regexes of
llama.cpp and Hugging Face, and UAX #31 identifiers. `c.is_alpha()` is the Alphabetic property (it also holds some
marks and `Nl` numbers) and `c.is_digit()` is ASCII only, so `٣`, `²`, `½` and `①` could not be classed. ail-llm
carried its own generated table. `std.unicode` already holds the Unicode 16.0 database and its generator already
reads the categories from `UnicodeData.txt`.

## Decision

- `unicode.category(c) str` gives the two-letter category, `"Cn"` for an unassigned code point.
- `unicode.is_letter`, `is_mark`, `is_number`, `is_punct` and `is_symbol` test the major class.
- The table is one more run table of `std/unicode/unicode.ail` (`T_CAT`, 10,330 characters), written by
  `tools/native/gen_unicode_text.py` with the others; a lookup is a binary search over the runs, as `bidi_class`.
- `tests/cases/std_unicode_category.ail`, written by the generator, checks the first and last code point of every
  run and the code points on either side (6,077) against `UnicodeData.txt`. Against Python's `unicodedata`
  (Unicode 15.1) every code point agrees except the 5,185 assigned in 16.0 and U+1171E, which 16.0 moved from `Mn`
  to `Mc`.

## Rejected alternatives

- **An enum for the category.** A string matches `\p{Lu}` spellings, `bidi_class` and `east_asian_width`, and the
  predicates cover the common tests without comparing strings.
- **Changing `is_alpha` or `is_digit`.** They are specified properties (Alphabetic, ASCII digits) that programs rely
  on; the new predicates sit beside them.
- **Predicates for Z and C.** `is_whitespace` covers the separators people test; none was asked for, so the API
  stays small.
