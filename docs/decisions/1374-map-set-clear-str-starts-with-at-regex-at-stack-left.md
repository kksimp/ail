# 1374. `Map.clear`, `Set.clear`, `str.starts_with_at`, `Regex.captures_at` and `find_at`, `task.stack_left`

- **Status:** Accepted
- **Date:** 2026-11-30
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** Standard library, collections, speed
- **Spec rules:** type.map.13, type.coll.39, type.str.22, std.regex.28, std.regex.29, conc.task.11
- **Issues:** ail#1788, ail#1757, ail#1789, ail#1756

## Context

Programs written in AIL for browsers and interpreters hit five gaps: `Map` and `Set` have no `clear`, and a map emptied by `remove` stays slow (2.7x on a small cycle after 200,000 keys); a lexer tests for a prefix at an offset with `s.slice(i, i + n) == p`, one string per test; a regex cannot start a search at an offset; an interpreter cannot read its remaining native stack; and a compiled `Regex` is copied on every bind.

## Decision

- `m.clear()` and `s.clear()` (type.map.13, type.coll.39): a table of a fresh map's size. A table of up to 64 entries is emptied in place; a larger one is replaced. A map whose last key goes through `remove`, past 64 slots, is reset the same way, which removes the slowdown without a new call. Experimental.
- `s.starts_with_at(i, p)` (type.str.22): compares in place at character index `i`; false outside `0..=len`. The second half of the issue, a char iterator, already exists: `for c in s.chars()` walks the text without a list (expr.loop.3). A `char` form is not added; a one-character `str` does the same with no allocation.
- `re.captures_at(text, from)` and `re.find_at(text, from)` (std.regex.28, std.regex.29): positions of the whole text, which stays in view for `^` and `\b`. They read the text once per call; a caller that loops should use `find_all`.
- `task.stack_left()` (conc.task.11): bytes between the stack pointer and the end of the thread's stack, per thread once workers exist. It does not change the runtime's stack check, which task start still turns off (ail#1741).

## Not done: a shared `Regex` handle (ail#1756)

A `Regex` that copies a reference needs a `ref` cell inside it. A `ref` may not be seen from more than one task (own.ref.2), so a program that shares a compiled pattern across a `par for` would stop compiling or race; and `ref` types are not `Hash` or `Ord`. The cost the issue measures is the binding copy (`re := r.pats[i]`), which the compiler can remove for every struct, not only `Regex` (ail#1746). That is the fix to wait for.

## Rejected alternatives

- **A `Regex` as `ref Program`:** above.
- **`regex.captures_at` as a function as well:** one spelling is enough; `std.regex.25` pairs are older.
- **A `str.chars_iter()`:** the loop form already does it.
- **Making the main thread's stack check work in tasks (ail#1741):** a runtime change in the collector's thread layout, not part of this batch.
