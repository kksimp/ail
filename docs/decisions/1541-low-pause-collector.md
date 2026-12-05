# 1541. Native: a low-pause collector, chosen automatically for programs that serve

- **Status:** Accepted (built in slices; each section below is filled by the PR that builds it)
- **Date:** 2026-12-05
- **Decided by:** Kaleb (2026-12-05: automatic choice for servers, the flag and `ail.pkg` only override it, no syntax, no speed loss for batch programs); the mechanism by AI (delegated, ADR 0076)
- **Topic:** 23 — Compiler architecture
- **Spec rules:** mem.gc.11 (when the collector is chosen, `--gc`), mod.pkg.13 (the `ail.pkg` `gc` key); mem.gc.12 held for the incremental mark's guarantee, if it has an observable one
- **Builds on:** [ADR 0944](0944-parallel-gc-marking.md), [ADR 1529](1529-parallel-sweep.md), [ADR 1540](1540-lazy-sweep.md)

## Context

The collector stops every thread for its whole mark. A server holding 200,000
sessions (`tools/perfbench/latency/reqlat`) pauses about 40 ms with four
threads and about 100 ms with one, after ADR 1529 and ADR 1540 took the sweep
out of the pause; the pause grows with the live data. C and Rust serve the
same load with a worst request of 0.3 to 1.8 ms. Marking in slices while the
program runs needs a barrier on pointer stores, which costs a program that
does not serve 2 to 5% for pauses it does not need, so the collector is
chosen per build.

## Decision

### Mode and barrier contract (this PR)

1. Heap state word 292 (`H_GCMODE`) holds the build's collector: 0 default,
   1 low-pause, set once at start-up. Word 293 (`H_MARKING`) is 1 while a mark
   runs in slices. Heap words, not global slots: a new global slot is unsafe
   until a seed that knows it is pinned.
2. The mark is a snapshot at its start (SATB): an object reachable then is
   marked, and an object allocated during the mark is born marked. Before a
   store overwrites a word that may hold a heap pointer in an object that may
   be older than the mark, the old word goes to the marker:
   `if hs(H_MARKING) != 0: gc_wb(old)` (`gc_mode.ail`). Stores that fill a
   new object need none. The runtime calls `gc_wb` / `gc_wb_range`; compiled
   code inlines the test and calls `gc_wb` on the slow path.
3. In a default build `H_MARKING` is never set, so the runtime's barriers are
   a load and a branch never taken, and compiled code has none.

### Choosing the collector (lane A)

*To be filled: which entry points make a build low-pause, `--gc`, the
`ail.pkg` key, byte-identical default builds.*

### Barrier in compiled code (lane B)

*To be filled: the MIR op, the store sites covered and the classes left out
with their reason, x64 and a64 code.*

### Barrier in the runtime (lane C)

The runtime's stores get the barrier through `store_wb.ail`: `store_wb_put`
(a store with its barrier), `store_wb_at`, `store_wb_word`, `store_wb_words`
and `store_wb_list` (a range of a list's elements, read by the element
block's kind: one word for `KIND_LDATA`, `w` for `KIND_FDATA + w`, none for
`KIND_ATOMIC`). Each first asks `store_wb_on()`, which calls nothing and goes
inline. As written it is `false`; a low-pause build gives it the body of
`gc_wb_on_lowpause`, a read of `H_MARKING` (lane A, `lower_gcmode.ail`, after
the runtime is lowered and before the inliner). In a default build the test
folds to false and the barrier code goes: a runtime-heavy microbenchmark (list swap, insert, remove, reverse,
sort; map set and remove; 112 M instructions) differs from the base by 1,800
instructions, the calls to `store_wb_put` at list growth. In a low-pause build
the test reads `H_MARKING`, a load and a branch outside a mark. Only a word
inside the heap reaches `gc_wb`.

The rule the audit applied: a store needs the barrier when it overwrites a
word that may hold a heap pointer, in an object that may be older than the
mark, or when it drops such a word from what the marker reads (a list's
`len` going down). No store was let off because its old value looked dead:
under SATB the old object may be the only path to children the program still
uses. Three orders matter:

- The barrier comes after any allocation in the same operation and before the
  store (an allocation can start a mark). `store_wb_put(a, v)` gets it right,
  since `v` is computed before the call.
- A block that replaces another (a list grown, a map rebuilt, a channel ring
  grown) is born marked and never read by the marker, so the old block must
  go to `gc_wb`: the copies in the new one are not traced.
- Elements moved in place (sort, reverse, swap, insert, remove, shuffle) are
  all given to `gc_wb` first: a marker reading the block at the same time
  could pass a moved element in both places.

Header words are changed by a compare-and-swap while a mark runs
(`store_wb_hdr`): the marker sets bit 8 while the program runs, and a plain
read-modify-write of a `ref` cell's bits or a list block's kind could write the
header back without it.

| Site (`compiler/rt/native/`) | Store | Barrier |
|---|---|---|
| `list.ail` `list_remove_at`, `list_insert` | tail moves down / up | `store_wb_list` over `[i, len)` |
| `list.ail` `list_clear`, `list_drop_last` | `len` goes down | `store_wb_list` over the dropped elements |
| `list.ail` `list_reverse`, `list_swap` | elements move in place | `store_wb_list` over the moved elements |
| `list.ail` `list_sort` (and `sort_str.ail` under it) | strings and lists move in place | `store_wb_list` over `[0, len)` for kinds 1 and 8+; kinds 0 and 2 are numbers |
| `random.ail` `random_shuffle` | elements move in place | `store_wb_list` over `[0, len)` |
| `core.ail` `list_grow`, `list_reserve`; `list_room.ail` | data word replaced | `store_wb_put` |
| `flat.ail` `flat_push`, `flat_push_refs`, `flat_gather`, `flat_reserve` | data word replaced | `store_wb_put` |
| `flat.ail` `flat_push_refs`, `flat_gather` | block kind changed in its header | `store_wb_hdr` |
| `refcell.ail` `refcell_enter`, `_leave`, `_show`, `_unshow` | header bits 9 and 10 | `store_wb_hdr` |
| `map.ail` `map_tables` | entry and index blocks replaced (rebuild, clear) | `store_wb_put` |
| `map.ail` `map_set` (both paths) | value replaced | `store_wb_put` |
| `map.ail` `map_remove` | key and value cleared | `store_wb_put` |
| `map.ail` `map_clear` (small table) | entries zeroed | `store_wb_words` over `used` entries |
| `chan.ail` `chan_put` | ring replaced on growth | `store_wb_put` |
| `chan.ail` `chan_take` | slot cleared, value handed out | `store_wb_word` on the value |
| `chan.ail` `chan_line_drop`, `chan_line_take`, `chan_unlock`, `chan_changed` | sleeper unlinked, pending sleeper replaced | `store_wb_word` / `store_wb_put` |
| `park.ail` `park_due` | a parked task's block leaves the lists and its stack is copied back | `store_wb_word` on the block, so the marker reads the saved stack |
| `park.ail` `park_run`, `park_due`, `park_body`, `park_now` | worker context and running task overwritten | `store_wb_words` over the context and `PW_REC`; `store_wb_put` |
| `park.ail` `park_tags_grow`, `park_fd_mark` | tag and descriptor tables replaced | `store_wb_put` |
| `net.ail` `net_room`; `net_http.ail` `hb_add` | read and header buffers replaced | `store_wb_put` |
| `net_http.ail` `pool_forget` | pool entries move down | `store_wb_words` |
| `net_http.ail` `pool_take`; `net_h2.ail` `h2_publish` | `NET_H2` replaced | `store_wb_put` |
| `net_h2.ail` `h2_dyn_evict`, `h2_dyn_add` | HPACK entries cleared, moved up | `store_wb_put`, `store_wb_words` |
| `net_h2.ail` `h2_stream_end`, `h2_block_done`, `h2_unqueue` | stream slot, current stream, queue head | `store_wb_put` |
| `net_h2.ail` `h2_stream_fail`, `h2_fatal`, `h2_goaway` | error texts | `store_wb_put` |
| `net_serve.ail` `serve_try` | `NET_ADDR` | `store_wb_put` |
| `tls_client.ail`, `tls_server.ail`, `tls_server12.ail`, `tls_copts.ail`, `tls_keys.ail`, `tls_mtls.ail`, `tls_ocsp.ail`, `tls_on_demand.ail`, `tls_quic.ail`, `tls_resume.ail`, `tls_suites.ail` | state words that hold buffers, keys, texts, configurations (`TS_PLAIN`, `TS_RAK`/`TS_WAK`, `TS_TR`, `TSS_MS`, `TSS_CFG`, `NET_TLS`, `NET_TLS_CFG`, ticket entries, ...) replaced or cleared | `store_wb_put` / `store_wb_put_atomic` (49 sites) |
| `fswatch.ail` `fw_add`, `fw_drop_tree`, `fw_poll_linux`, `fw_open_mac` | directory table replaced, entries set and cleared | `store_wb_put` |
| `scan.ail` `scan_chunk`, `fs_scan`; `proc.ail` `ps_read` | job and output buffers replaced | `store_wb_put` |
| `scan.ail` `sc_sort`, `os.ail` `os_sort_names`, `env_vars`, `zip.ail` `zip_sort` | names move in place | `store_wb_words` |
| `unwind.ail` `unwind_push` | argument word of a popped entry reused | `store_wb_put` |

The other stores in `rt/native` (about 3,000 sites outside `gc*` and `heap*`)
need none, by class:

- **Fresh objects:** the stores that fill an object made in the same
  operation (list, map, string, tensor, task environment, select table,
  TLS state at its creation). An object that a mark started while it was
  being filled is still only written over zero or never-handed-out words.
- **Past the length:** pushes, `extend`, `par_gather`, `map_append`,
  `chan_put`'s slot. Words at `len` and beyond left the list, map or ring
  through a store above that had the barrier.
- **Numbers and bytes:** element blocks of kind 11, strings, `bytes`, the
  numeric kernels (`rows*`, `tensor*`, `bblock`, `bmq`, `kvq`, `pack`, `nn`,
  `hash`, `tls_aes`, `tls_ecv*`, compression), counters, lengths,
  descriptors, handles (a socket's `NET_STREAM` holds a handle, an `int`).
- **Outside the heap:** global slots, the pool block, `sys_mmap` and
  `mem_alloc` memory (GPU state tables, the OS scratch area, `once`, the race
  and sanitizer tables). The roots are marked in the start stop, so a later
  store to a root hides nothing that was in it then.
- **Caches compared by identity:** a map's `lastkey`, `laste`, `misskey` and
  key cache, and the GPU buffer table's list addresses. A word overwritten
  there is never compared again, and while it is held the object's scan
  keeps it.

Left to other lanes, because the files are theirs:

- **Lane D (`task.ail`):** `task_new` (`T_KIDS`, the new record links the
  old head in a block born marked), `task_ran` and the traps (`T_RESULT`,
  `T_HEAD`, `T_OP`, `T_TAIL`), `mutex_set`, `mutex_swap`, `mutex_unlock`
  (`M_VAL`), `mutex_with` (`M_WHERE`), `mutex_enter`, `held_drop`,
  `held_release` (the held chain), `group_add` (array replaced),
  `task_block_on` (`T_BLK`), `task_wait_mark` (`T_WADDR`). The marker must set
  the mark bit with a compare-and-swap while the program runs, the partner
  of `store_wb_hdr`.
- **Auto-parallel leak fix (branch `claude/project-thread-u0x3te`, not yet
  merged):** `task.ail` `kids_prune` (`T_KIDS`, `T_SIB` relinks and the final
  `T_SIB = 0`), and the cleared chunk lists `T_ARGS + 8 * word` in
  `par_gather` and `flat_gather`. Whichever of that PR and this one lands
  second adds `store_wb_put` there.
- **Lane B (compiled code):** `rt.fill` with 8-byte elements, which x86-64
  assembles inline (`rep stos`), so its barrier belongs at the call;
  element and field stores the code generators inline.

### Incremental mark (lane D)

*To be filled: start and finish stops, slices paid by allocation, mark
buffers, black allocation, the goal.*

### Verification (lane E)

*To be filled: `AIL_GC_VERIFY=snapshot`, the stress runs in both modes, the
latency numbers.*

## Rejected alternatives

- **Low-pause for every program:** 2 to 5% slower pointer-heavy batch code
  (compilers, binarytrees) for pauses they do not need (Kaleb, 2026-12-05).
- **Write tracking by page protection (no compiler barrier):** measured on the
  cloud host: `mprotect` of a 512 MB heap takes 3 to 5 ms each way and a
  write fault 5.6 µs, and the marker's own mark-bit writes in object headers
  would fault in every slice.
- **Incremental update (a barrier on the new value, rescanning dirty
  objects):** needs a final rescan bounded by the writes during the mark,
  where SATB's final stop is bounded by the mark buffers; and stacks would
  need rescanning at the end.
- **Generational collection:** shortens collections of short-lived data, but
  a full collection of a large live heap still pauses for its whole length.
- **The runtime's barriers tested by `H_MARKING` alone, in every build:**
  the microbenchmark of lane C ran 1.7% more instructions (7 more per
  `map_set`) in a default build, a cost batch programs would pay for nothing.
- **New global slots for the mode and the flag:** unsafe until a seed that
  knows them is pinned (an older seed puts the program's global 0 there).
