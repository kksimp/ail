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
   marked, and an object allocated during the mark is born marked; an
   unzeroed one (`alloc_raw`) has its pointer-bearing words cleared then, since
   its caller may reach the finish before filling it and a word left from an
   old object would point at a block the sweep frees (2026-12-07). Before a
   store overwrites a word that may hold a heap pointer in an object that may
   be older than the mark, the old word goes to the marker:
   `if hs(H_MARKING) != 0: gc_wb(old)` (`gc_mode.ail`). Stores that fill a
   new object need none. The runtime calls `gc_wb` / `gc_wb_range`; compiled
   code inlines the test and calls `gc_wb` on the slow path.
3. In a default build `H_MARKING` is never set, so the runtime's barriers are
   a load and a branch never taken, and compiled code has none.

### Choosing the collector (lane A)

4. A build is low-pause when its lowered runtime holds `rt.net_sys_listen` or
   `rt.nlo_listen`: every listening socket is made by one of them (`net.listen`
   and so `http.run`, the TLS listeners, `net.listen_unix`; Windows goes through
   `net_sys_listen`). The test runs right after `lower_rt`
   (`compiler/mir/lower_gcmode.ail`, one dispatch line in `lower.ail`), on the
   functions the program really reaches, so a program that only imports
   `std.net` to dial out stays default. A UDP socket is not a listener.
5. `ail build --gc low-pause|default` and the root package's `package ... gc
   low-pause|default` (mod.pkg.13) override it; the flag wins, a dependency's
   key chooses nothing, any other value is an error. The driver
   (`main.ail runtime_gc`) adds `fn gc_pick_low_pause` or `fn gc_pick_default`
   to the runtime's text, which the lowering looks for, as it already does for
   `lim_loop_polls`. The choice is part of the build cache key, so editing
   `ail.pkg` rebuilds. Carrying the flag to the cache key takes about 25
   lines of `main.ail`, more than the one hot-file line ADR 0823 allows.
6. A low-pause build lowers `rt.gc_lowpause_start` (`gc_select.ail`,
   `hset(H_GCMODE, 1)`), `rt.gc_wb` and `rt.gc_wb_range`, gives
   `rt.store_wb_on` (the runtime barriers' test, false as written so a default
   build folds the barriers away) the body of `rt.gc_wb_on_lowpause` (`H_MARKING != 0`)
   before the inliner runs, calls the first at each return of
   `rt.init` (after `heap_init`, before `main` and its constants), and carries
   the note `gc\tlow-pause` in `Module.notes`. Later passes ask
   `gc_lowpause_module(m)` (lane B's barrier pass); the driver never prints
   the note.
7. A default build changes nothing: no note, no extra function, no call. On
   the cloud host, with the same runtime text, 217 of 221 programs (every
   perfbench program, the compiler itself, every example but four) build to
   the same bytes as before this section; the four are the examples that
   listen (`http2_hello`, `http_router`, `loopback`, `static_server`), now
   low-pause. Like any new runtime file, `gc_select.ail` moves the line
   numbers that traps inside later runtime files print.
   The gate's `build_cache` suite checks the choice by comparing executables:
   a batch program equals its `--gc default` build, a listener equals its
   `--gc low-pause` build, and the `ail.pkg` key and the flag over it.

### Barrier in compiled code (lane B)

1. A low-pause build (`gc_lowpause_module`, lane A) runs one more pass, last,
   after every loop pass and the collector polls
   (`compiler/mir/lower_barrier.ail`): it puts the MIR op
   `wbar` before each store of a user function that may overwrite a heap
   pointer in an object older than the mark. `wbar` carries the guarded
   store's address operands, `imm` and `fimm`, and names their form (`store`,
   `set`, `stx`, or `load64` for a `store64` primitive). A default build never
   runs the pass, so its code is byte-identical.
2. Code: the marking word is read through `global(HEAP)` and compared with
   zero, and a branch never taken outside a mark goes to a cold path after the
   function's blocks (x86-64 `mov`, `cmp`, `jne`; ARM64 `adr`, two `ldr`,
   `cbnz`; `x64/gen_wbar.ail`, `a64/gen_wbar.ail`). The cold path loads the
   old word, keeps the caller-saved registers around a call of `rt.gc_wb`, as
   a full `push` and a collector poll do, and jumps back, so no value leaves
   its register for the barrier. On ARM64 the old word is loaded before the
   stack pointer moves, since spill slots are `sp`-relative. A `set` out of
   bounds passes 0, and the `set` traps next.
3. Stores covered, by MIR op, when the stored value's type may be a heap
   pointer (anything but a number, flag, `char`, `f32`, sized integer, vector
   or unit):

   | op | sites |
   |---|---|
   | `store` (offset 0 or more) | struct fields (whole slots of packed structs too), `ref` fields, tuple elements, enum payloads, `any` box words, memo tables |
   | `set` | list elements |
   | `stx` (8-byte elements) | list elements after bounds-check removal, the words of flat list elements |
   | `store64` primitive | closure environment words, map values stored inline (`m[k] = v`), the table's last-key word, task records, chunk results |
   | `call rt.fill` of 8-byte pointer elements | a loop that stores one value into a run of elements (`fill.ail`); x86-64 emits the fill inline, so a call of `rt.gc_wb_range` over the run goes before it |

4. Left out, with the reason:

   | class | why none is needed |
   |---|---|
   | values of number, flag, `char`, `f32`, sized-integer and vector types; `storef`, `store8`, sized list elements, `vstx`, `lstore` | never a heap pointer, so the old word isn't either |
   | header words (negative offsets) | not a pointer |
   | objects in the frame (`salloc`) | the stack is a root, marked in the start stop |
   | globals (`prim global` bases) | roots, marked in the start stop |
   | an object from `rt.obj_new`, `rt.alloc`, `rt.env_new`, `rt.fnlit_new` or a `rt.list_new*` earlier in the same block with no call between, or an address in one | a mark starts and ends only at a call (the world stops at polls and allocations): the object is born marked, or no mark ran while it was filled |
   | stores past a list's length (`push`) | a word past `len` was left there by `pop` or `clear`, which hand it to the marker first (lane C) |
   | the runtime's functions (`rt.`) | they call `gc_wb` themselves (lane C); their inlined copies keep those calls |

5. `AIL_GC_BARRIERS=always` (a test hook; it also makes the build
   low-pause, lane A) makes every barrier take its cold path, so each
   barrier's address, load and call run while no mark is running
   (`rt.gc_wb` returns at once). With it, on the cloud host, the gate's
   `cases`, `nativex`, `std`, `sched`, `stress`, `native_misc` and `globals`
   suites pass on x86-64, and all 947 programs of `tests/native/run` print the
   same as a default build on x86-64 and, under qemu, on ARM64, except those
   that fail under qemu without barriers too (FFI libraries, a program that
   runs itself). A `wbar` in a MIR listing with no runtime is never made.
6. Cost in a low-pause build while no mark runs (callgrind, cloud host):
   0.0 to 0.1% more instructions on the perfbench programs and the allocation
   benchmarks (`regex_scan`, 53 barriers, +0.10%; `binarytrees`, whose stores
   fill new objects, has one). A default build is byte-identical: the 104
   perfbench programs on x86-64 and ARM64, and the compiler's own build.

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

`compiler/rt/native/gc_inc.ail`. In a low-pause build `heap_account` hands
each allocation to `gc_inc_account`, which starts a mark where the default
collector would collect, and pays the mark while it runs.

1. **Start (a stop):** finish any lazy sweep, flush the thread caches, mark
   from the roots (registers, stacks, globals) onto the mark stack, then let
   the threads go. No object is scanned in the stop. The leak report and
   `AIL_GC_VERIFY` keep the stop-the-world collector.
2. **Black allocation:** while marking, `H_FASTLIM` is 0 and the thread caches
   stay empty, so every allocation takes the slow path, which sets the new
   block's mark (a leaf string's side-map byte). With threads, a block of at
   most `MID_MAX` bytes comes from the thread's black cache (`gc_inc_alloc`),
   a second set of caches the inline fast paths never read, refilled under
   the allocation lock and used without it; every block it hands out is
   marked there. `tb_flush` empties the black caches a thread filled (word 0
   of the cache says so) at the start and the finish, so a block not handed
   out is never left marked. Before this, every allocation during a mark took
   the allocation lock.
3. **Pacing:** the mark gets a quarter of the goal's allocation (`room`). Each
   byte allocated owes `ratio / 16` units of mark work, where a unit is a byte
   scanned and a pointer found costs 48; `ratio` comes from the last mark's
   work, so the mark ends near the default collector's goal. Past
   `start + 2 * room` the mark finishes at once.
4. **Slices:** one thread pays at most 128 KiB of work per slice. With
   threads, the debt is paid after the allocation lock is let go, on the
   thread's own mark stack (mark bits set by compare-and-swap, so an
   allocator's header write is never lost); what a slice leaves goes to the
   shared stack. Idle workers mark while a mark runs. An object larger than
   16 KiB is scanned 16 KiB at a time, the rest queued as its next address
   plus 1.
5. **Finish (a stop):** take every thread's stack, drain what is left, then
   sweep (lazily, ADR 1540). A mark finishes when no stack holds work.
6. **The concurrent block lookup:** `gc_find` skips a class's page being
   filled past `H_BUMP`; those words change one after the other when the
   allocator takes a new page, and a pair read across the change can hide a
   live block. The marker's lookup (`gc_inc_find`) counts the window only in
   the block's own page, and rejects a header whose size does not fit the
   block. `gc_inc_mark_cas` does its common cases inline: a page of one small
   class or of leaf blocks.
   Amended 2026-12-22: the rest of a large object (point 4) is looked up with
   `gc_inc_find` too. It used `gc_find`, so a thread that went on with an object
   while another moved its class to a new page could find no block and read
   address 0 (`task_park_net` crashed in about 1 of 6,000 runs on 8 threads). An
   entry with no block is dropped: a block not handed out yet is born marked.
7. **Goal:** the heap goal is four fifths of the default's, for the garbage
   made during a mark. Words used: 297-299 and 444-447.
8. **The sweep's pace:** while pages are owed, an allocation sweeps one batch
   per MiB and the heap takes pages at its top rather than sweeping 32
   batches at once, so the owed sweep does not become a pause.

No observable guarantee is added, so mem.gc.12 stays unused.

Measured on the cloud host (4 cores), `reqlat` with 200,000 sessions and 2
million requests: worst GC pause 31 to 67 ms default, 0.15 to 1.9 ms
low-pause; worst request 36 to 67 ms default, 1.3 to 3.6 ms low-pause; p99.9 request 37 µs default, 28 to 34 µs low-pause; wall time 1.8 s
default, 2.2 to 2.4 s low-pause, about 28% more (the barrier and the
slow-path allocation), a cost only server builds pay;
peak RSS 434 MB default, 413 MB low-pause. Default builds are unchanged: the
added code runs behind `H_GCMODE` or `H_MARKING`.

With the black caches and the inline lookup (2026-12-07, same host, 15 runs
each, best run): 4 threads 1.41 s default, 1.81 s low-pause before, 1.60 s
after (+28% to +13%); 1 thread 1.65 s default, 1.83 s before, 1.79 s after
(+11% to +8.5%). Instructions at 1 thread (callgrind, 600,000 requests):
+18.9% to +10.7% over the default collector. What is left is mostly the mark
itself: about 12% more pointers marked (the snapshot keeps what dies during a
mark) at a higher cost each (compare-and-swap, the concurrent lookup), and at
4 threads the mark runs on the allocating thread where the default collector
marks with every core in its stop.

The black caches let the allocating thread outrun the marking threads: one
worker held all the work on its own stack, below the 256 entries at which a
stack shares half (`GCP_SHARE`), while the others waited, so marks reached
`H_IHARD` and the finish drained about 11 million units in the stop (2 ms
worst pause at 4 threads, 0.2 ms before). A concurrent marker shares from 32
entries (`GI_SHARE`) while the shared stack is empty: worst pause back to about
0.1 ms. Cloud, 4 cores, 9 interleaved runs, median (2026-12-12): reqlat 4
threads 1.73 s default, 2.00 s low-pause before, 1.58 s after; a parallel
program allocating short-lived lists over a large live heap (kksimp/ail#2474)
1.84 s default, 3.02 s before, 2.13 s after (+64% to +16%), with a third of
the context switches.

At the end of a mark an idle worker often saw another thread still in its
last slice, slept 1 ms (`gc_inc_wait_others`), found no work had moved and
stopped the world to share stacks that were already empty: in the same
parallel program, about 40 such stops and 800 sleeps a run, and every mark
lasted a millisecond or more past its work. The worker now looks again up to
`GI_WAIT_LOOKS` (16) times, yielding the processor, before it sleeps, and ends
the mark instead of stopping when no thread has work after the sleep. Same
host, 9 interleaved runs, median: 1.96 s against 2.03 s default and 2.14 s
before; reqlat at 4 threads unchanged, worst pause over 20 runs 0.14 ms.

### Verification (lane E)

1. `AIL_GC_VERIFY=snapshot` (`gc_snapcheck.ail`, heap words 294-296): when a mark
   ends, before its sweep and with the world stopped, every marked object's
   pointer words are read as the marker reads them (a list's first `len`
   elements; no words of strings, bytes or atomics). A word that leads to an
   allocated, unmarked object would be freed while reachable: the check
   names both objects (kind, size, heap offset) and exits 70. A default
   build also marks the heap again from the roots on one thread and compares
   (this checks the parallel mark, ADR 0944); a low-pause build does not,
   because its stacks are scanned only at the start and a frame pushed since
   may hold a stale word that a conservative re-mark would take for a
   pointer. The marks are put back, so the sweep frees what it would have.
   The default collector calls the check at the end of every collection,
   the incremental mark from its finish stop. `AIL_GC_VERIFY=snapshot-drop`
   unmarks one list's element block first, so the check must fail.
2. Marked objects that are unreachable at the finish are counted, not
   trapped. A snapshot mark keeps everything reachable when it began, and an
   object dropped during the mark is floating garbage until the next
   collection; trapping on it would fail every correct run.
3. `tools/stress/gc_lowpause.sh [PATTERN]` builds every `gc_*`, `task_*`,
   `chan_*`, `par_*` and `net_serve_gc` program of `tests/native/run` that has
   a golden, in each collector mode the CLI offers (`--gc default` and
   `--gc low-pause`), and runs each with the snapshot check at the default
   thread count and one thread, with the default goal and with
   `AIL_GC_GROWTH=25`, against its golden. It first checks that
   `snapshot-drop` fails. Four programs target the barrier:
   `gc_lowpause_lists` (element stores, swap, insert, `remove_at`, sort,
   `clear`, `extend`), `gc_lowpause_maps` (replace, remove and re-insert,
   growth), `gc_lowpause_refs` (`ref` chains relinked, enum payloads and
   closures overwritten) and `gc_lowpause_tasks` (lists passed over channels
   into old tables, `par for`).
4. `tools/perfbench/latency/srvlat` is a server over a local socket:
   `srvlat.ail` listens with `std.net` (so an automatic build is low-pause),
   one task per connection keeps its share of 200,000 sessions, and
   `srvlat_client.c` times each round trip; `srvlat.c` is the C twin.
   `run.py --gc auto,default,low-pause` builds AIL in each mode and reports
   p50, p99, p99.9, the worst request, the requests over 5 ms, the
   collector's worst pause and the server's peak RSS.
5. Measured on the cloud Linux host (2026-12-07, `tools/perfbench/README.md`):
   the worst pause falls from 37-109 ms to 0.1-0.4 ms (reqlat, srvlat), and
   an automatic build of srvlat picks the low-pause collector. reqlat runs
   14% longer on one thread and 36% on four in low-pause mode, more than the
   2-5% estimated; batch programs keep the default collector, so they do not
   pay it.

## Rejected alternatives

- **Black allocation in the inline fast paths** (the refill sets every block's
  mark bit, and the fast path keeps that bit when it writes the header):
  rejected because it adds a load to every allocation of every build, batch
  programs included. The black caches cost nothing outside a mark.

- **Choosing by the source text (an import of `std.net`, like the task
  runtime's choice):** a program that only dials out, or a library that has a
  listener the program never calls, would pay the barrier for nothing.
- **A field on `Module` for the mode:** `Module` is built in many places; the
  note needs no new field and survives the inliner like the other notes.
- **A new `ail.pkg` line (`gc low-pause` on its own):** the `package` line
  already holds the settings of the whole program (`caps`, `unsafe`).
- **Trap on marked objects that are unreachable at the finish (verify):**
  under a snapshot mark they are floating garbage, correct by design.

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
- **A collector thread that marks beside the program:** costs a core a
  one-thread program does not have; the threads that allocate pay instead,
  and idle workers help.
- **Helpers marking under the allocation lock:** the first build did; every
  allocating thread waited on the markers, and the finish came early with a
  full stack, 130 ms pauses.
- **Scanning a large object whole in one slice:** a 2.5 MB list block made a
  20 ms slice.
- **New global slots for the mode and the flag:** unsafe until a seed that
  knows them is pinned (an older seed puts the program's global 0 there).

## Amendment 2026-12-08: the automatic choice starts at the first listen (kksimp/ail#2485)

Decided by: AI (delegated, ADR 0076).

A program that only can listen paid for the low-pause collector on every run. ail-llm has a `serve --http` command, so
its CPU decode ran with the incremental marker: about 4.5% slower than `--gc default` on the M2 at bb65a7ec (13% when
this ADR landed). Whether a run listens is known only at run time, so a build that the listener roots make low-pause
(no `--gc`, no `gc` key) now starts with `H_GCMODE` 2: the default collector, with the barriers compiled in. The
first `listen` (`net_sys_listen`, `nlo_listen`) switches it to 1 under the allocation lock. No mark runs in the
default mode, so the switch falls between collections; the paced sweep starts from there. `--gc low-pause` and the
`gc` key still start low-pause at `init`.

Rejected: deciding by reachability at compile time. The listen call is reachable in such a program; only its
arguments decide. Rejected for now: a build note when low-pause is picked; with the switch, the choice no longer
costs a run that does not serve. What is left is the barrier's test of `H_MARKING` on pointer stores; the loops that
motivated this store floats and bytes, which have no barrier.

## Amendment 2026-12-09: an idle worker takes work a blocked thread holds (kksimp/ail#2519)

Decided by: AI (delegated, ADR 0076).

A thread's own mark stack is taken only by that thread, when it next pays for an allocation. A thread that queued
work there through the barrier and then blocked (a server waiting for a connection, a sleep) held the mark open for
as long as it waited: the idle workers saw work they could not take and woke every millisecond. With 4 workers an
idle process used 8% of a core; Allium's 65-thread pool used about 70%. Now a worker that finds no work it can take
waits 1 ms, and when no thread marked in that time (`H_IWORK` unchanged, the shared stack empty) it makes a short
stop that moves every thread's stack to the shared one (`gc_inc_share_all`). The workers then finish the mark
outside the stop, and the process goes idle. The stop only copies entries: 0.1 ms worst pause in the test, the
same as without it. Test: `tests/native/run/gc_lowpause_idle.ail` (CPU time from `/proc`, Linux only).

Rejected: finishing the mark in that stop (`gc_inc_end`): the stop then marks all that is left, 4.4 ms in the
test. Rejected: taking another thread's stack without a stop: its owner pushes to it with no lock. Rejected: a
blocked thread handing over its stack in `blocked_enter`: that code must keep no value across its calls (it records
the caller's registers for the collector), and it runs before every blocking system call.

## Amendment 2026-12-12: a low-pause stop counts like a default one in the goal (kksimp/ail#2474)

Decided by: AI (delegated, ADR 0076).

mem.gc.5 widens the goal while collecting takes more than about 6% of the run time, and counts a pause once for
every thread of the pool it holds, from the moment the others are asked to park (`gc_collect`). The low-pause stops
(`gc_inc_start`, `gc_inc_finish`, `gc_inc_share_all`) started their clock only after every thread had parked, and the
start stop counted once. In a program whose threads are mostly inside `par` regions, the wait to park is most of a
stop, so a low-pause build saw a share of about 1% where the default saw 3 to 8%, kept its goal near the live
bytes, and collected far more often: ail-llm's CPU decode (5 MB live, 265 `par` regions a token, 4 threads, a
6-token prompt and 32 tokens under callgrind) made 270 collections against the default's 61, each with at least two
stops that wake every worker. Now each low-pause stop starts its clock before the request to park and counts once per
held thread, as `gc_collect` does; the mark's slices are counted as before. The same decode then made 62
collections, and its instruction count (with kksimp/ail#2441's black thread caches) was 0.1% above the default
build's (1.5% before). `gc.stats()` pauses of a low-pause build now include
the wait to park, as the default's always did.

Rejected: a fixed floor for the low-pause goal (for example the default's 32 MiB per thread): it would hide the cost
in programs it does not fit, while counting the stops the way the default does lets one rule set both goals.
Rejected: ending a mark without the finish stop: the finish must scan what the threads' stacks still hold.

## Amendment 2026-12-22: a mark ends when its work is done, and the goal follows the live bytes (kksimp/ail#2969)

Decided by: AI (delegated, ADR 0076).

Under HTTP/2 load Allium's heap went from 150 to 701 MB with 50 to 75 MB live. About one mark in 18 ran on to its hard
limit (`H_IHARD`), everything allocated until then was born marked and counted as live, and the next goal, up to three
times the live bytes, doubled. Three causes in the marker:

- **A blocked thread's work with every worker busy.** The 2519 amendment lets an idle worker take it, and there was
  none. Now a thread that pays for an allocation, finds nothing to mark and sees no other thread marking ends the mark
  with `gc_inc_end`: its stop takes every stack, marks at most one slice, and lets the threads go on when more is left.
- **A wrong count of the work.** A block of a cache's page not yet handed out holds an old object's words, and a stale
  pointer can name it. When its first word read as a negative size, the block passed for an object and its scan took a
  huge number off the work done. The next mark was then paced for the least work, 13 times too slowly, and could not end
  in time. A negative size is now no object.
- **The goal counted what was allocated during the mark.** Most of that is garbage by the time the mark ends. A slow
  mark widened the goal, which gave the next mark more room to be slow in. `hg_goal_after` now takes those bytes off
  (`HG_BLACK`); what lives on counts at the next collection. `gc.stats()` and the census still show them.

Beside the marker, an ended task kept its list of finished children, so one stale word that named a server's connection
task kept every request task of that connection, about 20,000 records in this load. `finish_task` now drops the finished
ones (`kids_prune`), and `kids_prune` hands the links it changes to a running mark, which it did not.

Allium, 2 workers, 64 connections of 100 streams, 1 KB answers, 8 rounds of 6 s, resident memory after the first and the
last round: 336 and 699 MB before, 164 and 180 MB after. Tests: `tests/native/run/gc_lowpause_blocked.ail` (at 25 MB
live, a collection leaves 98 to 193 MB before, 30 to 66 MB after) and `tests/native/run/task_done_drops_children.ail` (25.8 MB
before, 0.2 MB after).

Rejected: taking a share of those bytes off the goal instead of all: the share that lives on is not known at the finish,
and the next collection counts it anyway. Rejected: a lower hard limit: a mark that is paced right ends well before it,
and a lower one only makes the final stop longer when it does not.

## Amendment 2026-12-23: a payment that finds no work lets its holder run

Decided by: AI (delegated, ADR 0076).

With more threads than cores a low-pause mark ran to its hard limit on almost every collection: the queued work sat on
the stack of a thread waiting for a core, and every allocating thread paid for nothing and went on allocating. In
`gc_lowpause_blocked` with 8 threads on 4 cores each collection left 98 MB where 25 were live, and 94% of the payments
scanned nothing. A thread whose payment finds no work, while another is in a slice, now yields its core
(`gc_inc_pay`). Each collection then leaves 36 MB and the longest pause falls from 10 to 2.5 ms; with as many threads as
cores nothing changes. `tools/stress/gc_lowpause.sh` now also runs at twice the cores.

Rejected: handing the unpaid budget back to the debt as well: 5 to 10 MB less, but the debt then grows while there is
no work at all and every later slice is the largest.

## Amendment 2026-12-24: a reused list is emptied through the barrier (kksimp/ail#3367)

- **Decided by:** AI (delegated, ADR 0076)
- **Spec rules:** [native.reuse.3](../spec/23-native.md)

The list-reuse pass (ADRs [0824](0824-native-loop-list-reuse.md) and
[0826](0826-native-reset-in-place.md)) emptied a list by storing 0 into its
length in line. That drops the elements with no barrier, and the pushes that
refill the block are stores past the length, which have none either. A mark
that began while the list held a turn's elements reads it only up to its
length, so it never reached them. A value they shared with a copy kept
elsewhere (a record's name, copied with the record into a longer-lived list)
stayed unmarked and the sweep freed it in use: records held other records'
names. Every low-pause build since this ADR had the fault; the default
collector has no barrier to miss.

In a low-pause build the pass now emits a call of `rt.list_clear`, which
hands the dropped elements to the mark (`store_wb_list`) and then sets the
length; `gc_mode_pick` links it. A default build keeps the in-line store and
its code is byte-identical.

`tests/stress/gc_lowpause_reuse.ail` checks every kept record's name. The
gate's `stress` suite now also builds each stress program with
`--gc low-pause` and runs it three times with `AIL_GC_VERIFY=snapshot`:
`conc_gc.ail` failed that check in one run of four, and nothing ran the pair.

Rejected:

- **A barrier at each push that refills the block.** It costs every push of
  every reused list for the whole run; the reset happens once a turn.
- **No reuse in low-pause builds.** Correct, and the stopgap
  (`AIL_OPT_OFF=reuse`), but it gives up the pass's gain (fannkuch 252M to
  160M instructions) where one call a turn keeps it.
- **A test of the marking word in line before the call.** It would need a
  new MIR form in both code generators to save one call a turn of the loop
  that owns the list, which also fills it.


## Amendment, 2026-12-28: the wait for another thread's work is an idle worker's sleep

A worker with no mark work left waits 1 ms for the threads that still hold some (kksimp/ail#2519). It slept on a word of the
collector and was not counted idle, so a task queued meanwhile woke nobody and started when the sleep ended. That is 1 ms on
Linux and macOS, but Windows rounds a wait up to a tick of its clock, as much as 16 ms: a frame that waited for the task took
as long, with no stop in the log to show for it.

- The worker now sleeps on the pool's own word and is counted idle (`gc_inc_nap`), so whoever queues a task or a region wakes it.
- With this sleep stretched to 15 ms on Linux, the longest wait for a small task went from 13 ms to 0.6 ms.
- `AIL_GC_VERIFY=snapshot-poison` sleeps 200 ms there, so `tests/stress/gc_lowpause_nap.ail` fails when a task has to wait for it.
- Rejected: a finer clock on Windows (`timeBeginPeriod`). It raises the whole machine's power use, Windows ignores it for a hidden
  window, and the task would still wait for the sleep.
