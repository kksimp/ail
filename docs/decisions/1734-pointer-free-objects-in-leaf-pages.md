# ADR 1734: Struct objects with no references go in pages the collector never reads

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)
- Amends: [ADR 1363](1363-leaf-pages-for-strings.md) (mem.gc.7: the leaf classes now hold more than strings)

## Context

A collection walks every element of a kept `List[S]` whose elements are objects. A 3D program that kept 200,000
`gfx3d.Instance` values paid 16 to 19 ms at every collection, while 40 MB of floats in one list cost 0.14 ms.
Instruction counts (callgrind, 200,000 instances, 10 collections) say where it goes: about 600 instructions an
element. An `Instance` is three objects (itself, its `Vec3` position and its empty `pose` list), and each
pointer the marking loop follows costs 100 to 150 instructions (find the page and the block, mark the header,
queue it, take it off the queue, scan it); reading the 23 words of the struct is about a quarter. It is not one
call per element, and the cache matters less than the work: 20,000 elements, which fit in the cache, cost the
same per element as 200,000.

## Decision

1. **Pointer-free objects are leaf blocks (mem.gc.7).** A struct whose every word is an `int`, a `float`, a
   `bool` or a `char` (the fields of native.flat.1, through struct fields kept in place), and a tuple of such
   values, is allocated by `rt.obj_new_leaf` in the leaf classes ADR 1363 made for short strings. The collector
   marks such a block in the side table and never reads or writes it. A late pass
   (`compiler/mir/lower_leafobj.ail`) renames the `rt.obj_new` calls by the type of their result, after the passes
   that remove objects or move them to the frame, so those still see every object. Calls of 56 bytes or fewer get
   the inline fast path (`rt.alloc_fast_leaf`). Windows, objects over 232 bytes, the leak report and
   `AIL_GC_VERIFY` keep ordinary blocks, as for strings. `AIL_OPT_OFF=leafobj` turns it off.
2. **An empty list is marked, not scanned.** A list with no room points at one of two shared element blocks
   (mem.layout.1), which every collection marks anyway. The marking loop no longer queues such a list. The
   low-pause collector's loop is left as it is: it marks while the program runs, and a list can get its first
   block meanwhile.

What may be a leaf: only types that cannot hold a reference. A raw pointer (`*T`), an optional (`int?` is a
pointer to a box), a `ref`, a function value, a string and every collection are excluded by the same test
native.flat.1 uses. An `int` field is taken as a number: nothing else keeps a block alive through an `int`
either (`List[int]`, `Map[int, int]` and lists of in-place number structs are not scanned). The structs the
lowering declares for the runtime to fill (`net.Conn`, `fs.Metadata`, `proc.Child` and the rest of
`lower_struct.ail`) are left out by name; their `int` handles are table slots today (`rt/native/net.ail`), and
this change does not rest on that. No std module stores an address through `store64`.

## Measurements

Cloud x86-64 (Xeon 2.1 GHz, one thread), main c914473b against this change. 200,000 kept elements, a
collection each time 1% of the live bytes is allocated, least of 7 interleaved runs; milliseconds a pause, then
peak memory in MB.

| kept list | main | this change |
|---|---:|---:|
| `List[gfx3d.Instance]` (23 fields; a `Vec3` and an empty list each) | 10.7, 56 | 6.1, 59 |
| the same with `scale` set (a second `Vec3`) | 12.3, 62 | 6.5, 66 |
| structs of 17 floats | 4.1, 35 | 0.6, 35 |
| the same, list shuffled | 9.3, 72 | 2.5, 64 |
| structs of 16 floats and a `V3` kept in place | 4.6, 38 | 0.6, 38 |
| structs of 16 floats, a `V3` and a list kept in place | 6.0, 46 | 5.2, 46 |

A Ryzen 9 5900X (WSL2), the same binaries and runs:

| kept list | main | this change |
|---|---:|---:|
| `List[gfx3d.Instance]` | 6.8, 56 | 4.8, 58 |
| the same with `scale` set | 8.5, 62 | 6.1, 66 |
| structs of 17 floats | 2.8, 35 | 0.5, 35 |
| the same, list shuffled | 15.2, 72 | 2.0, 75 |
| 16 floats and a `V3` kept in place | 3.0, 37 | 0.5, 38 |
| 16 floats, a `V3` and a list kept in place | 4.2, 46 | 4.1, 46 |

An Apple M2 (load 3 to 5 while it ran), the same runs, ms a pause:

| kept list | main | this change |
|---|---:|---:|
| `List[gfx3d.Instance]` | 7.3 | 4.9 |
| the same with `scale` set | 9.1 | 5.5 |
| structs of 17 floats | 2.9 | 0.4 |
| the same, list shuffled | 14.2 | 1.7 |
| 16 floats and a `V3` kept in place | 3.5 | 0.4 |
| 16 floats, a `V3` and a list kept in place | 4.1 | 4.1 |

Instructions for the `Instance` list (callgrind, 10 collections): 1,438 M to 1,015 M in all; marking 1,217 M to
808 M. The low-pause collector: 17-float structs 4.7 to 1.0 ms; `Instance` 20.3 to 15.5 ms at the median, the
least the same (its own marking loop still queues empty lists, see below). Peak memory moves by 0 to 3 MB: leaf
objects sit in pages of their own.

Other programs (callgrind, `AIL_OPT_OFF=leafobj` against on): binarytrees +0.05%, spectralnorm -2.75%, nbody,
wordfreq, fasta, raytrace, vm, lzr, gc_heap and gc_tree within 0.01%; outputs the same.

Checks: gate suites `nativex`, `stress` and `native_misc` green on Linux x86-64 (ARM64 through qemu in
`nativex`); `tools/stress/gc_lowpause.sh gc_` (31 programs, both collectors, three thread counts, two heap
goals, `AIL_GC_VERIFY=snapshot`): 372 runs, none failed. `tests/native/run/gc_leaf_objects.ail` keeps leaf
structs, tuples, optionals of them, 240-byte structs and lists that start empty through more than 40
collections, alone and from six tasks; it crashes when the runtime is changed to leave a list's elements or a
struct's string unmarked. `gc_leaf_shapes.ail` does the same for structs that look like numbers and hold a
reference: a function value, an optional number, an enum with a payload, a generic struct filled in with a
string, a list, a struct and a number, a `ref` cell, and tuples; it crashes when every struct object is sent to
the leaf pages.

## Rejected alternatives

- **Scan a long list a piece at a time**, so an object is scanned while its header is still in the cache. Slower
  in every run (12.0 against 10.2 ms): the queue order was not the problem.
- **A map of pointer words in each struct's header** (six groups in the free kind bits, so the loop reads only
  the groups with a pointer field). Built and measured: the same instruction count for `Instance`, whose optional
  fields are pointers spread over the struct. An exact map needs the size bits of the header, which 20 places
  read; not worth it for this gain.
- **Keep structs of up to 31 fields in place in their list** (the cap is 16). ADR 1161 measured it: memory
  doubles above 16 fields and reads get slower.
- **A different rule for when large allocations start a collection.** See below: the rule already follows the
  live heap.

## Large allocations and the next collection

Asked in the same job: 200 allocations of a 3.4 MB list gave 200 collections. Measured (cloud, one thread, a
float list of 3.3 MB made 200 times, two kept):

| live besides the lists | collections | paused in all | whole run | peak |
|---|---:|---:|---:|---:|
| nothing | 199 | under 1 ms | 51 ms | 10.5 MB |
| a 40 MB list of floats | 176 | under 1 ms | 51 ms | 53 MB |
| 30,000 structs with a string (weighing 2 MB) | 34 | 5 ms | 72 ms | 39 MB |
| 200,000 such structs (17 MB) | 22 | 19 ms | 84 ms | 49 MB |

With four pool threads the minimum is 32 MiB for each thread a collection holds: 5 to 22 collections in every
row, at 70 to 190 MB peak.

So nothing was changed here. A collection starts when the bytes allocated since the last one pass the goal, which
is the live bytes (never-scanned blocks count an eighth, ADR 1311), at least 4 MiB, and it widens while collecting
takes over 6% of the time (mem.gc.5). One 3.4 MB allocation passes the 4 MiB minimum only when almost nothing
scanned is live, and such a collection costs microseconds. With scanned data live the goal follows it. The cost
that was seen came from the price of each collection, which decision 1 and 2 cut.

## Consequences

- A kept struct of numbers costs a collection one byte of the side table; freeing one costs the sweep nothing
  until its page is reused.
- Leaf pages now hold objects of several kinds. `free_str` still frees only strings.
- A struct that gains a non-number field goes back to an ordinary object with no change in the program.
