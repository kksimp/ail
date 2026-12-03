# 1465. GPU weights from a mapped file with no `bytes` copies (std.gpu.54)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); asked for by ail-llm (kksimp/ail#2119)
- **Topic:** 13 — GPU
- **Spec rules:** [std.gpu.54](../spec/std-gpu.md)
- **Relates to:** [ADR 1438](1438-std-gpu-token-decoder.md), [ADR 1455](1455-gpu-kquant-float-products.md), [ADR 1016](1016-fs-map.md), [ADR 1400](1400-fs-map-shared-and-will-need-ranges.md)

## Context

`std.gpu.token` took a model's weights as `bytes` (`QPart`, `KPart`). A program slices them from an `fs.map` view (a slice
is a copy), `upload_qmat` joins the parts with `concat` (another copy), and `Device.upload` assembled each 8-byte word from
single bytes into a 1 MiB staging block before a `memcpy`. ail-llm measured a 4-bit 7B on an 8 GB M2 at 75 to 99 s from start
to the first token (the upload alone 28.5 to 37 s), with 5 to 6 GB of swap, against mlx-lm's 10 to 18 s and llama.cpp's
1.6 s load with its weights mapped; on the 1.5B the upload ran at well under 1 GB/s.

## Decision

1. `Device.upload` copies with one `memmove` from the bytes. A runtime function `gpu_vec_addr` gives the address of a
   `bytes` value; the checker accepts a `bytes` parameter only for `extern c "ail:rt" fn gpu_vec_NAME`, the runtime's own
   functions for std.gpu (std.gpu.8), so `ffi.decl.3` is unchanged for C.
2. `Device.upload_range` and `Buffer.put_range` copy a range of `bytes` with one `memmove`, so a program never slices.
3. `Device.map_range(view, off, n)` makes a Metal buffer over the file's own pages of an `fs.map` view
   (`newBufferWithBytesNoCopy`, whole 16 KiB pages around the range). `Buffer.at` is the range's start inside those pages,
   and every binding adds it, so the kernels are unchanged. The runtime function `gpu_vec_mapped` recognises a whole view by
   the tag `fs.map` writes in its head block, as `fs.unmap` does; anything else, an offset that is not a multiple of 16 (the
   products load 8 and 16 bytes) or Vulkan, is a copy of the range.
4. `token.upload_qmat_at` and `upload_kmat_at` take ranges of the view (`Span`, `QSpan`, `KSpan`). A one-part MLX matrix
   (o, down, the head) and every K-quant part are the file's pages. The parts of a stacked MLX matrix (q, k, v; gate, up),
   which a file does not hold side by side, are copied once from the pages into one buffer, so the products keep their one
   job a matrix.

The weights that are mapped live in the system's file cache, not the program's heap: under memory pressure the system drops
and rereads them instead of swapping them.

## Consequences

- No `bytes` copy is left on the way from a file to the device; load is the pages' read, the stacked MLX parts' one
  `memmove`, and the pipelines' compile.
- The stacked MLX matrices are still private copies (about two thirds of an MLX model's layer weights). Making them the
  file's pages needs one product job a part, which costs dispatches in every token; that is a separate measurement.
- A buffer over a view is read-only for kernels, and `fs.unmap` of its view before the buffer is released makes a later
  kernel read fault.

## Rejected alternatives

- **One buffer over the whole file.** A Metal buffer has a maximum length (on an 8 GB Mac below the size of a 7B), and a
  buffer a tensor needs no bookkeeping of shared ranges.
- **A general `bytes` address in `std.mem`.** It would let any program hold the address of collected memory; the runtime
  function is reachable only from std.gpu.
- **Keeping the staging block and assembling words faster.** Every byte would still pass through the CPU twice; one
  `memmove` is the floor of a copy.
