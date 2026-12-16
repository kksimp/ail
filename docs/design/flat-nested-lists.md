# Flat nested lists (#1642): state and plan

Non-normative. Issue #1642 asks the compiler to store a rectangular `List[List[float]]` as one block
with a row stride, since values have no identity (own.val.1) and no program can tell. The designer
put it after 0.3 (2026-11-28). This note records where it stands on 2026-12-12 and the order of the
remaining steps.

## Where the cost is today (ail-llm, 2026-12-12)

Measured with a 1.5-billion-parameter 4-bit model, cloud x86-64, 4 cores (a shared box, so CPU time, not wall time):

- **Decode holds no nested float list.** A token is `List[float]` vectors; the KV cache is flat
  blocks and half-precision bytes, the weights are read in place from the mapped file. Nothing
  here changes decode tokens per second.
- **Prefill** keeps activations feature-major, `x[f][t]`. A sampled profile of a 280-token prefill
  is the products' kernels and their waits; allocation and copies are under 2% of the samples
  (one `copy_bytes` sample in about 130).
- **Memory:** peak resident 1.15 GB is the mapped file. The owned heap is about 159 MB for about
  15 MB live in prefill, 8 MB in decode: that gap is the heap goal's floor (32 MB per collecting
  thread, `heap_goal.ail`), not the shape of the lists.

So the 15 to 25% #1642 expected came from November's allocator lock (8.4% of prefill samples),
which the per-thread allocation caches (ADR 0943) and the call-site fast path (ADR 1559) have since
removed. What is left of the nested form is copying and per-row headers.

## Step 1 (landed with this note): `flatten` of a fresh receiver moves

`[rows(b) par for b in 0..n].flatten()` copied each of its 8,960 rows deep. It now moves them
(ADR 0629, amended). ail-llm prefill: 2.6% less CPU time (9.6 s to 9.35 s, three pairs) and 6% fewer
collections (130 to 122), the same tokens.

## The remaining steps, in order

1. **Move out of a local at its last use** for `flatten`, `chunks` and `concat`: extend
   `elide_moves` (`lower_move.ail`) with a copy keyed on the receiver rather than its own argument.
   Small and local; worth it when a program shows the pattern.
2. **Rows of one block for a nested zero or range comprehension**
   (`[[0.0 for _ in 0..n] for _ in 0..m]`): one element block of `m * n` floats and `m` headers
   that point into it. Needs the collector to keep a block alive through an interior data pointer
   and the list code to read a row's room from the header, not from `data - 8` (`flat_room`), so a
   row that grows reallocates. Removes `m - 1` allocations and keeps the rows adjacent; the per-row
   header loads remain.
3. **A strided representation** (`List[List[T]]` as `len`, `cols`, one block) chosen per binding
   where the checker sees rows of one length that never grow, with `xs[i]` a view and a copy only
   where a row escapes. This is the issue's full ask; it is a core-representation change and needs
   the designer before it starts (AGENTS.md, escalation 2).
4. **Specialise callees** that only read or write elements for the strided form, as generics are,
   and report flattened bindings in `ail perf --explain`.

## Rejected alternatives

- **Doing step 3 first.** It is the large change, and the measurement above finds little left for it
  to win in ail-llm; steps 1 and 2 are unobservable and small.
- **`Grid[float]` as the answer.** It is the explicit form and already one block; it does not help
  code written with nested lists, which is what #1642 is about.
