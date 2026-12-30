# 1331. Half-precision stores, a half-precision dot, and paging hints for `fs.map`

- **Status:** Accepted
- **Date:** 2026-11-28
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for in kksimp/ail#1633 (priority 6 of the ail-llm gap list); no syntax and no type
- **Topic:** 04 — Types; 17 — Std (fs); Language models
- **Spec rules:** type.bytes.21, type.bytes.22 ([04-types.md](../spec/04-types.md)); std.fs.42 ([17-std.md](../spec/17-std.md))
- **Extends:** [ADR 1325](1325-bytes-f16-reads.md), [ADR 1316](1316-list-dot-and-mul-add.md), [ADR 1016](1016-fs-map.md)
- **Relates to:** [ADR 1305](1305-experimental-std-modules.md)

## Context

A pure-AIL model runner keeps its key and value cache as `List[float]`: 114.7 KB a position for a 28-layer, 2-KV-head model with 128-wide heads, 470 MB at 4,096 positions. Half precision is a quarter of that (117 MB), and is what llama.cpp keeps by default. ADR 1325 added the half-precision reads and left the pushes out because no program had asked; the runner now asks, and also asks that attention read the cache in place, since widening a block into a temporary list costs more than the scores. Separately, `fs.map` pages a file in on first touch, so a model's first token takes one fault per 4 KiB of a 0.87 GB file.

## Decision

- **`xs.push_f16_le(x)` and `push_f16_be`** on `List[u8]` (type.bytes.21) append the half-precision number nearest to the `float`, ties to even, rounded once from the double. Rounding from the double (not through `f32`) is one IEEE conversion with no double rounding, and does not depend on which instruction a target has. It is a runtime function over the double's bits (`bytes_conv_f16_pack`), so every target gives the same bits by construction. There is no `push_bf16_le`: it was not asked for, and a `bfloat16` is the top half of an `f32`, so a program that wants one has `push_f32_le` and a slice.
- **`xs.dot_f16_le(b)`** (type.bytes.22) on `List[float]` and `List[f32]` is `xs.dot(ys)` with `ys` the numbers of `b` widened exactly: the same 16-partial-sum order and rounding as ADR 1316, so the same bits on every target and the same as widening first. `b` must be `2 * xs.len()` bytes or the call traps. Slices of either operand are read in place, the bytes slice counting bytes. The kernel `rt.vec_dot16h` is `rt.vec_dot16` with the second operand widened as it is read: `vcvtph2ps` then `vcvtps2pd` (F16C is in x86-64-v3, ADR 0005) on x86-64, `fcvtl`, `fcvtl2` and the `.2d` forms on ARM64 (ARMv8.2-A has them, ADR 0006). Its AIL body in `rt/native/dot.ail` is the definition.
- **`fs.will_need(view, at, n)`** (std.fs.42) is `madvise(MADV_WILLNEED)` over the pages of the range, clipped to the view; an `n` that is not positive, or a range with nothing in it, does nothing, and a refusal is ignored. It has no result, so no output depends on it. On Windows it does nothing: `PrefetchVirtualMemory` wants a range handle this view layout does not keep, and a hint that cannot change results is safe to leave out.
- **`fs.drop(view, at, n)`, `fs.lock(view, at, n) ! IoError` and `fs.unlock`** (std.fs.43; kksimp/ail#1645, folded in): `madvise(MADV_DONTNEED)`, `mlock` and `munlock` over the same page range. Dropping a page of a private read-only file mapping is safe: it is read again from the file. A refused lock fails with the error's kind; Windows fails with `other` (a `VirtualLock` wiring is a follow-up) and `drop` is a no-op there. The ranges are `(at, n)`, as `fs.will_need`'s, and the functions take the view (not methods), as `fs.map`'s siblings do.
- All of these are experimental in 0.3 (ADR 1305).
- **`fs.unmap(view)`** (std.fs.44, #1645; the coordinator chose this form for the designer): the range is mapped again, anonymous and with no access, so the file's pages and the file are released and a stale copy of the `bytes` faults instead of reading freed memory. The address range stays reserved (it holds no memory), which keeps it safe without collector support. A view is recognised by a tag the map writes in its head block, so a `bytes` that is no view is left alone. Windows does nothing.
- **Not done here: a writable `fs.map_shared` (#1645).** It needs a mutable buffer type that `bytes` is not: a core type, for the designer after 0.3.

## Amendment 2026-11-28: fast reads of half-precision numbers

ail-llm measured `b.bf16_le(at)` at about 9 ns against 1 ns for a table lookup. The cause was the widening itself: `rt.bytes_conv_f32_bits` allocated 8 bytes to turn a single's bits into a `float`, for both `bf16_le` and the normal numbers of `f16_le`. Now:

- **Scalar reads** (`bytes_conv_f16_bits`, new `bytes_conv_bf16_bits`) are integer arithmetic on the double's bits (`bits_float`): a normal number rebiases its exponent, a subnormal is its mantissa times a power of two (exact), an all-ones exponent maps to 2047. No allocation: about 2 ns a read (a 65,536-entry table is about 1 ns, and its 512 KB evicts the cache in a hot kernel).
- **`b.f16s_le(at, n)` and `b.bf16s_le(at, n)`** (type.bytes.28) give a `List[float]` of a run: one range test and one call, and a vector kernel (`rt.vec_f16w`, `rt.vec_bf16w`: `vcvtph2ps` or `vpmovzxwd`+`vpslld` then `vcvtps2pd` on x86-64; `fcvtl`/`fcvtl2` or `shll`/`shll2` then `fcvtl` on ARM64) for blocks of 8. About 1 ns a number including the list. A kernel's AIL body is its definition. NaN payloads: the hardware widening quiets a signaling NaN and the arithmetic does not, so the payload of a NaN read is not defined (type.bytes.20).
- Rejected: **a table inside the runtime** (the cache cost above), and **bulk forms returning `List[f32]`** (ail-llm's lists are `List[float]` today; the packed `List[f32]` is a separate change).

| Read | before | after |
|---|---|---|
| `b.bf16_le(at)` | 9 ns | 2.0 ns |
| `b.f16_le(at)` | 9 ns | 2.2 ns |
| table lookup `tab[b.u16_le(at)]` | | 0.9 ns |
| `b.bf16s_le(at, 4096)` per number | | 1.0 ns |
| `b.f16s_le(at, 4096)` per number | | 0.95 ns |

(`tools/perfbench/micro/half_read.ail`, x86-64 Linux cloud Xeon.) Tests: `bytes_f16_bulk` (all 65,536 patterns against numpy's float16 and the hardware's single-precision read), `bytes_f16_bulk_trap`; the existing `bytes_f16` golden is unchanged. The ARM64 kernels are untested here (no ARM64 runner); their encodings were checked with llvm-mc.

## Measurements

x86-64 Linux (cloud Xeon, one core), `tools/perfbench/micro/dot_f16.ail`, ns per multiply-add (widening each half with `f16_le` into a list, then `dot`, against `dot_f16_le`):

| n | widen then `dot` | `dot_f16_le` | `dot_f16_le` of windows |
|---|---|---|---|
| 64 | 10.9 | 0.21 | 0.22 |
| 1,024 | 8.4 | 0.12 | 0.12 |
| 4,096 | 10.5 | 0.11 | 0.11 |
| 262,144 | 22.4 | 0.33 | 0.33 |

`dot_f16_le` costs about what `dot` on doubles does (0.105 at 1,024, ADR 1316), so a half-precision cache costs no speed at attention-sized lengths and a quarter of the memory.

Not measured here: the cold first-token time with and without `fs.will_need`, because the cloud container cannot drop the page cache and has no 8 GB Mac's memory pressure; and the ARM64 kernel, because no ARM64 runner exists in the cloud (the Mac gate runs `list_dot_f16`, which compares it with numpy's order and the widened `dot`). The hint is an addition that cannot change a result, so it is safe before it is measured.

## Tests

`bytes_f16_push` (the pushes against numpy's `float16(x)` of the same doubles: 29 edge values and 20,000 values from far below the smallest subnormal to far above the largest number, by a checksum), `list_dot_f16` (every length 0 to 69 and five more, equal bit for bit to `dot` of the widened list; windows, a struct field, `List[f32]`; and three sums against numpy in the fixed order), `list_dot_f16_trap`, and `fs_will_need` (every range form on a mapped view; `strace` shows the `madvise` calls).

## Rejected alternatives

- **An overload of `dot` taking `bytes`.** The element kind would be implicit; as in ADR 1324 the name says what the bytes hold, and `dot_f16_le` says the byte order too.
- **`f16` and `bf16` types or a packed `List[f16]`.** A type-system design ADR 1325 left open; the `bytes` form covers the cache and a mapped file with no new type.
- **`push_f16_le` through `vcvtps2ph` or `fcvt`.** Those convert from `f32`: a double rounded to `f32` and then to half can round twice, and the two targets would need a pinned rounding mode. The integer conversion is exact and the same everywhere; a kernel for a bulk push can follow if a profile asks.
- **Collector-owned mappings (unmap when unreachable).** Frees the address space too, but touches the collector's finalisation, which this change does not need.
- **A `will_need: true` argument of `fs.map`.** It hints only at map time, before the program knows which tensor comes first, and changes the signature of a function that is not experimental.

## Amendment 2026-12-08: `fs.drop` on Windows (kksimp/ail#2484)

Decided by: AI (delegated, ADR 0076).

`fs.drop` calls `VirtualUnlock` over the range's whole 4 KiB pages on Windows. On pages that are not locked it fails
with `ERROR_NOT_LOCKED` but removes them from the process's working set, the documented effect a program wants after
reading a large range once (copying model weights to a GPU kept 7 to 17 GB counted as in use). The refusal is ignored,
as `drop` ignores refusals elsewhere; the view stays mapped and a later read faults the pages back from the file.

Rejected: `DiscardVirtualMemory` and `OfferVirtualMemory`. Both are for private committed memory and may lose its
contents; a file view must keep them.

## Amendment 2026-12-30: `fs.lock` on Windows

`fs.lock` and `fs.unlock` call `VirtualLock` and `VirtualUnlock` over the same whole pages, and an empty range does
nothing there too (std.fs.43). Until now both failed with `other` on every call, also for an empty range. Windows
allows a process only a small amount of locked memory by default, so a large `lock` is refused with `other`.

Decided by: AI (delegated, ADR 0076).
