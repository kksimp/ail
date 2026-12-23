# 1725. `attend_q8_0_at`: blocks of an 8-bit cache that share one piece of memory

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076); number to be given by the integrator
- **Topic:** 04 — Types; bytes
- **Spec rules:** `type.bytes.65` ([04-types.md](../spec/04-types.md))

## Context

`attend_q8_0` takes a `bytes` for every 16 positions of keys and another for the values. A Q8_0 row of `w` numbers is
`w / 32 * 34` bytes, so a block of 16 is 4,368 bytes with its header at `w` 256 and 8,720 at 512. The heap has classes of
5,120 (three a page of 16,960) and 10,240 bytes (eight in five pages) for them: 30% and 22% of the cache is empty.
In ail-llm at 16,000 tokens that is about 75 MB for Qwen2.5 1.5B and 60 MB for Llama 3.2 1B, and half the distance to
llama.cpp's memory with its own 8-bit cache.

A program can't join blocks itself: the offsets `kb` and `vb` are the same for every block of a call, and a slice of
`bytes` is a copy.

## Decision

`attend_q8_0_at` and `attend_q8_0_ml_at` are `attend_q8_0` and `attend_q8_0_ml` with one more argument, `at`: the byte
offset of each block in its `ks[j]` and `vs[j]`. A cache keeps its full blocks many to a piece, and its open block and
the ones it has not joined yet each on their own at offset 0.

The assembled kernels do not change. They read each block's address from a list of words; the runtime writes those
addresses, moved by `at`, into the call's scratch. Each block's rows are checked against the bytes of its piece as
before.

## Measured

ail-llm with 31 blocks to a piece, 8,000 tokens in an 8-bit cache, 4 threads on x86-64: Granite 3 1B A400M 1,181 to 1,121 MiB
at the peak, Qwen2.5 1.5B 1,228 to 1,176 MiB, prompts as fast as before (within 2%), the same text.

## Rejected alternatives

- **More size classes in the heap.** Classes of 2,112, 4,224 and 8,448 bytes made ail-llm's prompts 6% slower, probably
  because neighbours then share the low bits of their addresses (ADR 1158). A joined piece is a large span, and the
  collector has fewer blocks to visit.
- **Blocks of more positions.** The kernels' block of 16 positions fixes the bits (an online softmax, block by block),
  and an open block is copied as it grows, a token at a time.
- **An offset list for keys and one for values.** A cache lays both out alike, so one list says it; `kb` and `vb` still
  tell the heads apart.
- **The same for `attend_f16`.** Its blocks can put keys and values in one piece already (`vb` past the keys), which
  leaves 4% empty at the common widths.
