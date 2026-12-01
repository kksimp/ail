# 1422. `(?l)`: the JavaScript line terminators in `std.regex`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, regex
- **Spec rules:** std.regex.30 (std.regex.10 and std.regex.20 name the flag)
- **Issues:** ail#1901

## Context

A browser's JavaScript engine ends a line at `\n`, `\r`, U+2028 and U+2029; `std.regex` ends it at `\n` only. The first half of ail#1901, a search from an offset with the text before it in view, is `find_at` and `captures_at` (ADR 1374).

## Decision

A new flag `l`, off by default: `(?l)`, `(?ml)`, `(?l:...)` and `(?-l)`. Under `(?ml)`, `^` matches at the start of the text and after any of the four, and `$` at the end of the text and before any of them. Under `(?l)` without `s`, `.` takes none of them. `\r\n` is two terminators, as in JavaScript. A pattern without `l` is unchanged. The flag is part of the pattern text, so no new function or type is needed. `.` compiles to a negated class and `^` and `$` to two new assertion kinds; the matcher stays linear.

## Rejected alternatives

- **A `compile_with(pattern, options)` entry point:** a second way to say what the flag syntax already says, and a flag also works inside a group.
- **Changing `m` to the JavaScript set:** breaks RE2 and Go patterns that rely on `\n` alone.
- **A `u` or `j` letter:** `l` names what it changes (lines); no other regex flag letter is taken for it.
