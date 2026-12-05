# 1519. Interpolation finds its text builder once; a lone `int` hole writes the number straight

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, ADR 0076; criterion: speed, output unchanged)
- **Topic:** 23 — Implementation (native runtime)
- **Spec rules:** none (lex.str.7, type.str.3 unchanged: the text is byte for byte the same)

## Context

An interpolation with a number, `char` or `bool` hole builds in the thread's text builder (ADR 0582,
ADR 0599). Each piece (`rt.sb_begin`, `rt.put_int`, `rt.sb_str`, ...) looked the builder up again;
once the worker pool has started that is `sb_threaded`, `thread_slot` and `worker_index` (a stack
range test), about 45 instructions a piece. In gcchurn (`s := "{i}"` 30 million times) the lookups were
19% of all instructions, and AIL was 1.23x gcc -O2 although it ran fewer instructions than C.

## Decision

- Lowering (`compiler/mir/lower_str.ail`) calls `rt.sb_open` once: it empties the builder and
  returns its address, which does not move while the builder grows. The pieces are `rt.sb_text_at`,
  `rt.put_int_at`, `rt.sb_char_at`, `rt.put_bool_at` and the result `rt.sb_str_at`, each given that
  address.
- An interpolation that is one `int` hole and nothing else (`"{n}"`) is `rt.fmt_int`, as `n.to_str()`
  is. `rt.fmt_int` counts the digits against powers of ten, allocates the string at its size, and
  writes two digits at a time from a table of the pairs "00" to "99", the magnitude kept negative so
  the smallest `int` needs no special case. It no longer goes through the builder.

## Measurements

Cloud x86-64 (Xeon 2.3 GHz), AIL_THREADS=1, min of 7 interleaved runs:

| | main | this ADR | gcc -O2 | instructions (3 M strings) |
|---|---:|---:|---:|---:|
| gcchurn | 1.200 s | 0.741 s | 1.031 s | 1,969 M to 1,083 M |
| gcints | 0.939 s | 0.655 s | 0.819 s | 2,249 M to 1,370 M |

The C twins use `sprintf` and `malloc`; a C program with its own digit loop would be faster still.

## Rejected alternatives

- **Thread-local storage for the builder.** The native runtime keeps no TLS register; the stack-range
  lookup is how every per-thread slot is found, and doing it once per interpolation is enough.
- **One digit a time in `fmt_int`.** 185 instructions a 7-digit number against 147 with pairs.
