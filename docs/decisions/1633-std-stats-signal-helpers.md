# 1633. `std.stats`: `interp`, `gradient`, `argmax`, `nanmedian`

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library
- **Spec rules:** `std.stats.13`-`std.stats.16` ([std-stats.md](../spec/std-stats.md))
- **Requested by:** the designer, for the AIL port of Lyric Studio, whose sound code copied these four NumPy helpers in two places (2026-12-19).

## Context

The port's `dsp/` and `listen/` packages each had their own copies of NumPy's `interp`, `gradient`, `argmax` and `nanmedian`. Kaleb's rule for the port: what it builds that other programs would want goes to the standard library.

## Decision

- The four helpers go in `std.stats`, not a new `std.signal`: they are small list-in, list-out functions with the same never-trap contract, and a new module would cost an import and a name.
- A bad `xp` (not increasing, or a length that doesn't match `fp`) gives `none`, not a trap, as every other `std.stats` function (std.stats.1).
- Only `nanmedian` of NumPy's `nan*` family: pitch tracks mark unvoiced frames with NaN; the rest can come when something needs them.

## Consequences

The port drops its two copies. Results match NumPy on the values the port's tests print.
