# 1445. Slicing a large non-ASCII string continues from the last offset found

- **Status:** Accepted
- **Date:** 2026-12-01
- **Decided by:** AI (delegated, ADR 0076), non-syntax calls delegated by the designer through the coordinator
- **Topic:** 4 — Types
- **Rules:** no new rule; `type.str.7` and `type.str.15` results are unchanged. No new syntax
- **Issue:** #1985

## Context

A string holds UTF-8 bytes, so `s.slice(a, b)`, `s.char_at(i)` and `starts_with_at` find character `a` by counting
from byte 0: O(a). The count is word-at-a-time (0.19 ns per character), yet a loop over a 1 MB page that slices
near the end of it is O(n^2): 170 µs per call at offset 900,000.

## Decision

`str_char_off(p, i)` remembers, per thread, the last character index it resolved and its byte offset, and counts
on from there when the next index is not behind it. The memo holds the string's address, byte length and
character count, and the collection count of the heap (`gc.stats` `collections`). Nothing is freed and no address
is reused between two collections, so a memo with the same collection count and the same address is the same
string. Strings under 256 characters, and all-ASCII strings (an index is the byte offset), skip it.

## Rejected alternatives

- Checkpoints inside the string (a table every 128 characters after the bytes): needs room at creation for every
  large non-ASCII string, a flag in the header read at ~700 sites, and a branch in every string allocation.
- A byte-offset slice method: a new API every caller must learn, and the character index is what programs have.
- A memo keyed on the address alone: a freed string's address can be reused by another string.

## Consequences

A rising-offset loop is O(n) in total (900,000-character offset: 170 µs to 0.27 µs per slice). A slice behind
the memo, or of another string, counts from byte 0 as before and pays one memo write. ASCII strings are untouched.
