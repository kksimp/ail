# 06. Memory model and allocation

Chapter key: `mem`

> **Status:** Drafted (partial). This chapter collects what a program may
> observe about memory, what it may not rely on, what `unsafe` changes, the
> limits and the variables the runtime reads. It decides nothing new: every rule
> transcribes an accepted ADR or points at the chapter that owns the rule
> (`own`, `conc`, `unsafe`, `run`). Where the ADRs describe the native
> runtime's heap, the rule is tagged `[definitional]`: it describes the
> implementation, and a program must not rely on it. Not yet specified: the
> formal weak-memory model (`conc.mm.1` waits for it), generational or precise
> collection (ADR 0563 names them as later work), and a block table for
> `std.mem` (ADR 0969).

AIL is garbage-collected and memory-safe, by decision. A program never frees
memory itself in safe code, and the collector never runs code of the
program's own (`mem.nospec.3`).

## What a program may rely on

**mem.safe.1** — Safe code has no dangling reference and no use after free. A
value, a `ref` cell or a list element that a program can still name stays valid
for as long as the program can name it. Storage is reclaimed only when no
binding, parameter, field, element, task or global can reach it. *(ADR 0062,
ADR 0063, ADR 0563)*

```ail rules=mem.safe.1,mem.ref.1
struct Counter
    n int

fn Counter.bump(mut self)
    n += 1

fn make() ref Counter
    ref Counter(n: 7)

fn main()
    c := make()
    c.bump()
    print(c.n)
```

**mem.safe.2** — Safe code cannot cause a data race (`conc.race.1`). The memory
model is defined on an abstract, weakly-ordered machine and not on any
processor's ordering (`conc.mm.1`); atomics are sequentially consistent unless
the program asks for less (`conc.atomic.1`, `conc.atomic.2`). *(ADR 0025)*

```ail rules=mem.safe.2
struct Profile
    id int

fn load_profile(id int) Profile
    Profile(id)

fn main() !
    a := spawn load_profile(1)
    b := spawn load_profile(2)
    print(a.wait()?)
    print(b.wait()?)
```

**mem.safe.3** — Safe code has no operation that frees memory, takes an
address, or reinterprets storage. Those are the unsafe operations
(`unsafe.op.1`), and `mem.unsafe.1` says what they change. *(ADR 0106)*

```ail error=unsafe.op.1 rules=mem.safe.3
use std.mem

fn main()
    xs := mem.alloc(4, 0)
    print("ok")
```

**mem.val.1** — Values are independent: binding, assignment, passing without
`mut` and returning each produce a value that no other name can change
(`own.val.1`). Sharing storage under the hood is allowed only when this holds
(`own.val.2`). Shared mutation exists only through `ref` (`own.ref.1`), and a
`ref` cell is confined to one task unless it is wrapped in a synchronised type
(`own.ref.2`). *(ADR 0060, ADR 0063, ADR 0025)*

```ail fragment rules=mem.val.1
struct Point
    x int
    y int

a := Point(x: 1, y: 2)
mut b := a
b.x = 6
assert(a.x == 1)
assert(b.x == 6)
```

**mem.ref.1** — A `ref T` cell is managed by the collector. It lives while any
copy of the `ref` value is reachable, even after the function that made it has
returned, and it is not copied when the `ref` value is (`own.ref.1`,
`own.ref.5`). Two `ref` values are equal exactly when they refer to the same
cell (`own.ref.6`); that identity is the only thing about a cell's place in
memory that a program can observe. *(ADR 0063, ADR 0192)*

```ail fragment rules=mem.ref.1,mem.nospec.2
struct Box
    v int

a := ref Box(v: 1)
b := ref Box(v: 1)
c := a
assert(a == c)
assert(a != b)
```

**mem.place.1** — [definitional] Where a value lives, in a register, on the
stack or on the heap, is not observable. An implementation MAY keep a value off
the heap when it can show that the value does not outlive its use, and MUST
keep every rule of this chapter when it does. `native.stack.2` is one such placement. *(ADR 0012, ADR 0923)*

## The collector

**mem.gc.1** — [definitional] The standard runtime reclaims heap storage by
tracing: storage that no root reaches is reclaimed, and nothing else is. The
roots are the running tasks' stacks and registers and the program's global
slots. There is no reference counting, so a cycle of values does not keep
itself alive. Programs keep memory alive by keeping it reachable, so a program
"leaks" only by holding what it no longer needs; `ail leak` (`san.leak.1`,
`san.leak.2`) reports that. *(ADR 0563, ADR 0969)*

```ail rules=mem.gc.1,mem.nospec.1
fn main()
    mut total := 0
    for i in 0..2000
        xs := [i, i + 1, i + 2]
        total += xs.len()
    print(total)
```

**mem.gc.2** — [definitional] The native collector stops the world, marks from
the roots and sweeps. It does not move objects. It reads the stack and registers
conservatively: a word that points anywhere inside an allocated block keeps that
block alive, interior pointers included, and a pointer one past the end of a
block does not. Objects are scanned precisely by kind (a string or a block of
scalars holds no pointers). A list's element block that a stack or register word
points into is scanned whole; the end a growing list has not used is cleared, except in blocks under 512 bytes.
A thread asleep in the runtime's own waits counts as parked, and so does one that waits for the graphics card in
`std.gfx3d` or `std.gpu`; it does not go on while the threads are stopped. A thread in any other C call
delays a collection until the call returns (ADR 1877).
With tasks on threads, every other thread parks at
its next allocation, lock wait, task wait or loop turn before the collector
scans its stack. In a program that may start threads, each turn of a loop in
program code is a stop point, with two exceptions. A run of a loop that a counter it
tests on every turn ends within 4,096 turns of the run's start has none (the loop around it, if any, stops), unless its
turns hold loops or calls and together do more than 4,096 turns of a small loop. In a small loop with no such counter
(`while n != 1`) only every fourth turn is one. Recursion that never allocates has none,
and delays a collection until it allocates or loops. *(ADR 0562, ADR 0563,
ADR 1384, ADR 1693, ADR 1876)*

**mem.gc.3** — [definitional] A scalar that happens to look like a heap address
can keep a block alive. The cost is memory, never correctness, and a program
MUST NOT rely on a particular object being reclaimed. *(ADR 0563)*

**mem.gc.4** — [definitional] The native heap is a reserved region of address
space (up to 16 GiB, halved until the system accepts it) cut into pages of
16,448 bytes, with a page table. Objects of up to 8,192 bytes, header word
included, come from 36 size classes; larger ones take whole pages. Every object
has a header word before its first byte: the kind in bits 0 to 7, the mark in
bit 8 and the payload size in bits 16 to 63. Memory returned by an allocation
is zeroed. A run of whole pages for a large object is the lowest run of free pages
that is long enough, found from an index of the free runs, not by walking the page
table, so the cost of a large allocation does not grow with the size of the heap.
Nothing a program observes changes. *(ADR 0562, ADR 1413)*

**mem.gc.5** — [definitional] A collection runs when the bytes allocated since
the last one exceed the heap goal: the live bytes after it, and at least
4 MiB, so the heap peaks near twice the live data. While collecting takes
more than about 6% of recent run time the goal widens, to at most three times
the live bytes and 32 MiB, and it narrows again when the share falls. When more
than half of the bytes allocated since the last collection survive it, the
4 MiB minimum doubles at once, without a trial, up to the same 32 MiB (ADR 1563). With
threads a collection's pause counts once for every thread of the pool it
holds, and the 32 MiB becomes 32 MiB times those threads, at most 256 MiB. On a
heap under 48 MiB a widening is a trial: it is undone, and not tried again for
a while, when the run time per allocated byte rose by more than 1% over the
next few collections; the
toolchain's own compiler (`compiler/main.ail`) may widen to five times, with a goal
of at most 1 GiB or twice the live bytes, whichever is more (ADR 1697). A
goal above 256 MiB is held so that the live bytes and the goal fit in
three quarters of the pages the heap holds plus the memory the system has
available (Linux: `MemAvailable`; macOS: free, file-backed and purgeable pages;
Windows: available physical memory), and never below one times the live bytes; a
program's own settings (`mem.gc.9`) are left as they are. After a
collection, free pages the next goal does not need go back to the system
(on Windows in a low-pause build only); a low-pause build (`mem.gc.11`) gives them back in pieces of about half a
megabyte while the program runs, never within a stop, and on Windows not before no collection has needed them for two
seconds, longer when what went back was soon in use again. Blocks the collector never scans (strings, bytes and lists
of bytes, bools, `char`s, `int`s, `float`s or sized numbers) count an eighth of their size toward the live bytes the goal
is taken from. A list whose element block is larger than a size class grows
where it stands when the pages after it are free, and otherwise moves, so a
growing list leaves no dead copy behind. When the process has
worker threads, each thread allocates from a cache of its own and takes the
shared lock only to refill it. When the heap spans 32 MB or more, the threads
parked for the collection help mark; a process with one thread starts up to
three threads for that once a collection has paused it 2 ms, and they sweep with it. Neither changes what a program observes.
*(ADR 0564, ADR 0943, ADR 0944, ADR 1187, ADR 1226, ADR 1311, ADR 1334, ADR 1464, ADR 1686, ADR 1697, ADR 1761, ADR 1762)*

```ail rules=mem.gc.2,mem.gc.3,mem.gc.4,mem.gc.5
fn main()
    mut keep := List[List[int]]()
    mut seen := 0
    for i in 0..3000
        row := [i, i * 2, i * 3, i * 4]    # short-lived: unreachable after the iteration
        seen += row.len()
        if i % 1000 == 0
            keep.push(row)                 # reachable: survives every collection
    print("{seen} {keep.len()}")           # 12000 3
```

**mem.gc.6** — [definitional] An object whose block is above 8,192 bytes and at
most 14,336 bytes (header word included) comes from one of three mid-size
classes of 10,240, 12,288 and 14,336 bytes, packed several to a span of pages
(5, 3 and 7 pages), so a block above half a page does not take a whole page.
A larger object takes whole pages as `mem.gc.4` says. A thread takes
mid-size blocks from the shared heap under the lock, not from its cache.
Nothing a program observes changes except its memory use. *(ADR 1359)*

```ail rules=mem.gc.6
fn main()
    mut rows := List[List[int]]()
    for i in 0..400
        mut r := List[int]()
        for j in 0..1300                   # 10,400 bytes: a mid-size block
            r.push(i + j)
        rows.push(r)
    print("{rows.len()} {rows[399][1299]}")    # 400 1698
```

**mem.gc.7** — [definitional] A string whose block is 232 bytes or fewer
(header word included) comes from classes of its own, kept in pages of their own
on the native targets other than Windows. The collector records that such a
string is reachable in a table beside the heap and never reads or writes the
string, so a collection costs nothing per live string beyond the pointer to it.
The object of a struct whose every field is a number, a `bool` or a `char`
(through struct fields kept in place, `mem.layout.6`), and of a tuple of such
values, comes from the same classes when it fits, and is never read either: no
field of it can hold a reference. A struct with any other field (a string, a
collection, an optional, a `ref`, a raw pointer, a function value) keeps an
ordinary object. A list with no room, which shares one element block with every
other (`mem.layout.1`), is marked without being scanned.
Nothing a program observes changes except its run time and memory use; the leak
report (`mem.tune.1`) and `AIL_GC_VERIFY` allocate these blocks in the ordinary
classes. `AIL_OPT_OFF=leafobj` builds a program whose struct objects are all
ordinary. *(ADR 1363, ADR 1734)*

```ail rules=mem.gc.7
fn main()
    mut names := List[str]()
    for i in 0..2000
        names.push("name {i}")
    for i in 0..200000
        junk := "{i}"                      # short-lived: never kept
        if junk.len() > 99
            names.push(junk)
    print("{names.len()} {names[1999]}")   # 2000 name 1999
```

```ail rules=mem.gc.7
struct Point
    x float
    y float
    z float

fn main()
    mut kept := Map[int, Point]()
    for i in 0..2000
        kept[i] = Point(x: i.to_float(), y: 1.0, z: 2.0)   # no field holds a reference
    for i in 0..200000
        junk := [i, i + 1]                                 # short-lived: collections run
        if junk.len() > 2
            kept[0] = Point(x: 0.0, y: 0.0, z: 0.0)
    p := kept.get(1999) else Point(x: -1.0, y: 0.0, z: 0.0)
    print("{kept.len()} {p.x}")   # 2000 1999.0
```

**mem.layout.1** — [definitional] An empty list that has been given no room (`[]`, `List[T]()`, a
comprehension over an empty range) takes no element block of its own: its element block is one shared
block that is never written, and its first push gives it a block. Nothing a program observes changes
except its memory use and run time. *(ADR 1423)*

```ail rules=mem.layout.1
fn main()
    mut xs := List[int]()
    mut names := List[str]()
    print("{xs.len()} {names.len()}")   # 0 0
    xs.push(7)
    names.push("a")
    names.push("b")
    print("{xs} {names}")               # [7] ["a", "b"]
```

**mem.layout.2** — [definitional] A variant field whose type is a struct of one to eight fields, each a number or
a text, is kept in the enum value itself, not as a separate value. Nothing a program observes changes: a field read
from a variant is a value that is copied when stored, as before, and `==`, ordering, text, map keys and patterns see the
same fields. *(ADR 1424)*

```ail rules=mem.layout.2
struct Pos
    line int
    col int

enum Node
    Num(pos Pos, v int)
    Pair(l Pos, r Pos)

fn main()
    p := Pos(line: 3, col: 4)
    n := Node.Num(p, 7)
    q := Node.Pair(l: p, r: Pos(line: 5, col: 6))
    match n
        Num(pos, v) => print("{pos.line} {pos.col} {v}")   # 3 4 7
        _ => print("no")
    match q
        Pair(l, r) => print("{l.col} {r.line}")           # 4 5
        _ => print("no")
    print(n == Node.Num(Pos(line: 3, col: 4), 7))          # true
```

**mem.layout.3** — [definitional] The variant of an enum value takes no word of the value's own: the
runtime keeps it with the value's bookkeeping, so a variant with one field is no larger than the field and
a variant without fields takes none. Nothing a program observes changes except its memory use and run time.
*(ADR 1425)*

```ail rules=mem.layout.3
enum Value
    Num(n float)
    Flag(b bool)
    Nothing

fn show(v Value) str
    match v
        Num(n) => "num {n}"
        Flag(b) => "flag {b}"
        Nothing => "nothing"

fn main()
    for v in [Value.Num(1.5), Value.Flag(true), Value.Nothing]
        print(show(v))   # num 1.5, flag true, nothing
```

**mem.gc.8** — `std.gc` gives a program a say in when the collector runs and a view of
what it cost. `gc.hint() bool` is "now is a cheap moment": when at least half of the
bytes the heap goal allows have been allocated since the last collection it collects now
and returns `true`; otherwise it does nothing and returns `false`. It never collects
sooner than that, so calling it in a loop costs a load and a compare. In a program built with
`--gc low-pause` it starts a collection that goes on beside the program and returns `true`
at once; while one runs, or its memory is still being taken back, it does nothing and returns
`false`. `gc.stats()` returns
a `Map[str, int]` with `collections` (since the start), `pause_us` (all pauses),
`max_pause_us` (the longest), `hinted` (collections a hint started, one ahead of
`collections` while that one runs) and `live_bytes` (after the last collection). Neither needs a capability. The time of a collection stays
unspecified (`mem.nospec.1`); a hint changes when, not whether, memory is reclaimed.
The pauses are not the whole cost of a collection: a sweep left to the allocator is paid
after the pause. A program that draws frames should time its frames and judge by the
longest, not by `max_pause_us`.
*(ADR 1397, ADR 1762, ADR 1874)*

```ail rules=mem.gc.8
use std.gc

fn main()
    mut keep := List[List[int]]()
    for i in 0..1000
        keep.push([i, i])
    ran := gc.hint()                          # false: little allocated since the start
    s := gc.stats()
    print(keep.len())                         # 1000
    print((s.get("collections") else -1) >= 0)  # true
    print(ran)                                # false
```

**mem.layout.4** — [definitional] A struct of 17 or more fields with two or more `bool` fields keeps its `bool`s as
bits of shared words, not a word each. Nothing a program observes changes: reads, writes, `mut` places, copies, `==`,
text and map keys see the same fields. *(ADR 1454)*

```ail rules=mem.layout.4
struct Page
    id int
    a int
    b int
    c int
    d int
    e int
    f int
    g int
    h int
    i int
    j int
    k int
    title str
    dark bool
    wide bool
    loaded bool
    cached bool

fn main()
    mut p := Page(
        id: 1,
        a: 2,
        b: 3,
        c: 4,
        d: 5,
        e: 6,
        f: 7,
        g: 8,
        h: 9,
        i: 10,
        j: 11,
        k: 12,
        title: "t",
        dark: true,
        wide: false,
        loaded: false,
        cached: true,
    )
    q := p
    p.wide = true
    p.dark = false
    print("{p.dark} {p.wide} {p.loaded} {p.cached}") # false true false true
    print("{q.dark} {q.wide} {q.loaded} {q.cached}") # true false false true
    print("{p == q} {p.title} {p.k}") # false t 12
```

**mem.layout.5** — [definitional] A `Map` or `Set` that has never held an entry takes no entry array or index of its
own: both are one shared block that is never written, and its first insert gives it its own. Nothing a program observes
changes except its memory use and run time. *(ADR 1478)*

```ail rules=mem.layout.5
fn main()
    mut seen := Set[str]()
    mut ages := Map[str, int]()
    print("{seen.len()} {ages.contains("ann")}")   # 0 false
    seen.add("ann")
    ages["ann"] = 31
    print("{seen} {ages}")                          # {"ann"} {"ann": 31}
```

**mem.gc.9** — A program can trade memory for collections. `AIL_GC_GOAL_MB` is the least
number of megabytes allocated between two collections, and `AIL_GC_GROWTH` is the growth
in percent of the live bytes (the bytes allowed between collections are the live bytes
times it, so 50 keeps the heap near one and a half times the live data). Each is a
positive whole number or the program exits 2 (`run.limit.4`). `gc.tune(goal_mb int,
growth int)` of `std.gc` sets the same two while the program runs; 0 leaves one of them
automatic, and a goal over 1,048,576 megabytes or a growth over 100,000 percent traps. A
setting replaces the matching part of the adaptive heap goal (`mem.gc.5`): the others keep
adapting. The least takes effect at once, and so does going back to automatic with 0
(ADR 1563), then with the growth given in the same call; otherwise the growth takes effect at the next
collection. Neither
changes what a program prints or returns, and neither needs a capability. *(ADR 1414)*

An opt-in amends mem.gc.5: with `AIL_GC_BOUND=1` in the environment (off by default) and a pool of more than one
thread, the least goal is the adaptive floor less the live bytes, and never less than half the floor, so a large
live set does not stack a whole floor on top of itself. It trades more collections for a smaller heap span
(ail-llm prefill: about 24% more collections, 176 to 143 MB). One thread, `gc.tune` and `AIL_GC_GOAL_MB` are
unchanged; the default memory use is unchanged. *(ADR 1560, amendment)*

```ail rules=mem.gc.9
use std.gc

fn main()
    gc.tune(64, 50)                           # at least 64 MB between collections, growth 50%
    mut keep := List[int]()
    for i in 0..1000
        keep.push(i)
    gc.tune(0, 0)                             # back to the adaptive goal
    print(keep.len())                         # 1000
```

**mem.layout.6** — [definitional] A struct field whose type is a struct of one to eight fields, each a number, a text
or a `ref`, is kept in its parent's slots, not as a separate value. Nothing a program observes changes: a field read is
a value that is copied when stored, writes through `mut` places reach only that parent, and copies, `==`, ordering,
text, map keys and patterns see the same fields. *(ADR 1481)*

```ail rules=mem.layout.6
struct Pos
    line int
    col int

struct Token
    text str
    at Pos

fn main()
    mut t := Token(text: "x", at: Pos(line: 3, col: 4))
    u := t
    p := t.at
    t.at.line = 9
    t.at = Pos(line: t.at.line, col: 1)
    print("{t.at.line} {t.at.col} {u.at.line} {p.col}")   # 9 1 3 4
    print(t == u)                                        # false
```

**mem.layout.7** — [definitional] A struct keeps a `List[T]` field's length, capacity and elements in its own slots,
not in a separate list object. Nothing a program observes changes: a field read is a list that is copied when stored,
and pushes, `mut` arguments, copies, `==`, ordering, text and map keys see the same list. *(ADR 1482)*

```ail rules=mem.layout.7
struct Node
    id int
    kids List[int]

fn main()
    mut a := Node(id: 1, kids: [])
    a.kids.push(2)
    b := a
    a.kids.push(3)
    ks := a.kids
    a.kids = []
    print("{a.kids} {b.kids} {ks}")   # [] [2] [2, 3]
    print(a == Node(id: 1, kids: []))  # true
```

**mem.gc.10** — [definitional] The registers a thread publishes when it parks are the
callee-saved registers its caller had when it called the parking routine, whichever
registers the routine's own code uses. A value held only in such a register of a thread
parked at a loop's stop point, a lock wait or a task wait is therefore a root
(`mem.gc.2`). *(ADR 1418, ADR 0599; kksimp/ail#1923)*

**mem.gc.11** — A program that listens (`net.listen`, `http.run`) gets the low-pause
collector, others the default one. Chosen this way, the low-pause collector starts when the
first socket listens; until then the program runs the default one, so a command-line program
with a server mode keeps the default collector on its other runs. `ail build --gc
low-pause|default` and the `gc` key (`mod.pkg.13`) override the choice, and their low-pause
starts with the program. Output does not change. *(ADR 1541)*

```ail rules=mem.gc.11
fn main()
    print(1)                                  # 1: a batch program, the default collector
```

**mem.gc.12** — [definitional] Every word of a native function's stack frame is zero before
its code runs. A slot the function has not yet written therefore never holds a word an
earlier call left at that depth, so the conservative scan of `mem.gc.2` does not take a dead
object of a returned call for a root. A slot keeps its value after its last use, so a frame
still running can keep a dead object alive until the slot is written again or the function
returns (`mem.gc.3`). `AIL_OPT_OFF=framezero` at build time leaves frames as the stack had
them (for measurement). Output does not change. *(ADR 1653)*

```ail rules=mem.gc.12
fn total(n int) int
    xs := [i for i in 0..n]
    xs.len()

fn main()
    print(total(1000))                        # 1000: the list is garbage once total returns
```

**mem.gc.13** — *(experimental)* `gc.reserve(mb int)` of `std.gc` makes sure that `mb` megabytes of the heap are free
and in memory before it returns, so the work after it does not wait on the system for new pages. From then on a
collection gives no free pages back below that many (`mem.gc.5`); `gc.reserve(0)` ends that, and a later call replaces
the earlier one. Calls made at the same time share the work, so a program readies a large amount on all of its pool with
a `par for` whose every iteration makes the same call; each returns when no page is left to take. Under a memory cap
(`run.limit.2`) or near the end of the heap's region it readies what fits, without a trap. The memory counts as the
program's from the call on. A negative number, or one over 1,048,576, traps. It changes neither when a collection runs nor
what a program prints or returns, and needs no capability. *(ADR 1696)*

```ail rules=mem.gc.13
use std.gc

fn main()
    par for _ in 0..task.threads()
        gc.reserve(32)                        # the threads touch 32 MB between them
    rows := [[i * k for k in 0..5000].sum() par for i in 0..200]
    print(rows.sum())                         # 248700250000
    gc.reserve(0)                             # collections may give the pages back
```

## What a program may not rely on

**mem.nospec.1** — The time of a collection is unspecified. A program MUST NOT
depend on whether or when memory is reclaimed. The only effects of collection a
program can see are its run time, its memory use (`mem.limit.1`) and what
`ail leak` and `AIL_GC_STATS` report (`mem.tune.1`). *(ADR 0564)*

**mem.nospec.2** — Addresses are unspecified. A program MUST NOT rely on the
address of a value, on the order of addresses, or on an address staying the
same, even though the native collector does not move objects at present
(`mem.gc.2`). Cell identity (`mem.ref.1`) is the only observation of a place
that the language defines. *(ADR 0563, ADR 0063)*

**mem.nospec.3** — The collector runs no code of the program's. There are no
finalisers. A unique value's `drop` runs when its scope releases it
(`own.uniq.3`, `own.uniq.7`), in the order `own.uniq.4` gives, and never at a
collection. Anything a program needs done at a known point, such as closing a
file or releasing a lock, it puts in a unique type or a `defer`
(`own.defer.1`). *(ADR 0066, ADR 0191)*

```ail rules=mem.nospec.3
unique struct Lock
    id int

impl Drop for Lock
    fn drop(mut self)
        print("unlock {id}")

fn main()
    a := Lock(id: 1)
    print("held {a.id}")
```

**mem.nospec.4** — [definitional] The size of the heap and of a process are unspecified. The
figures in the ADRs (`binarytrees 20` in 80 MiB, a 10 GB stream of short-lived
lists in 16 MiB) are measurements of one implementation, not guarantees.
*(ADR 0564)*

```ail rules=mem.place.1,mem.nospec.4
fn total(n int) int
    xs := [n, n + 1, n + 2]                # may live in a register, on the stack or on the heap
    xs[0] + xs[1] + xs[2]

fn main()
    print(total(1))                        # 6, whatever the placement or the heap size
```

## What `unsafe` changes

**mem.unsafe.1** — Inside `unsafe` a program can leave the guarantees of
`mem.safe.1` to `mem.safe.3`. A raw pointer `*T` has no owner and is not
traced (`unsafe.ptr.1`), and the collector does not free what a raw pointer
points at. `std.mem` allocates from C's own allocator, outside the collected
heap, so a block that is not freed leaks, and one the program frees is its own
to free once (`unsafe.mem.1`, `unsafe.mem.2`, `std.mem.1`). A read or write
past the end of a `std.mem` block, or in one already freed, traps; the same
access to memory from anywhere else is not checked (`unsafe.ptr.5`,
`unsafe.ptr.6`). A program's `unsafe` blocks can be listed (`unsafe.block.4`).
*(ADR 0106, ADR 0434, ADR 0435)*

```ail rules=mem.unsafe.1
use std.mem

fn main()
    unsafe
        xs := mem.alloc(4, 0)
        for i in 0..4
            xs.offset(i).write(i * 10)
        print(xs.offset(2).read())
        mem.free(xs)
```

## Limits

**mem.limit.1** — `ail run --max-memory MB` and `ail test --max-memory MB`
stop a run that uses more than `MB` megabytes, with `trap[run.limit.2]`
(`run.limit.2`, `run.limit.4`). A native executable reads the same limit from
`AIL_MAX_MEMORY_MB`, or from the value `ail build --max-memory` baked in, and
prints its trap as `run.limit.5` and `run.limit.6` define (chapter
[21](21-trace.md)). The
native check counts heap bytes in use when the heap takes a new chunk, not
resident memory, so it fires a little later than a count of resident memory would. A program
the system cannot give more memory to also traps `run.limit.2`, so a run that
exhausts the heap ends with a trap and exit status 1, never silently.
*(ADR 0288, ADR 0562, ADR 0726)*

```ail tool=run,--max-memory,16,FILE status=1 expect=run.limit.2 rules=mem.limit.1
fn main()
    mut xs := [0]
    while true
        xs.push(1)
```

## Variables the runtime reads

**mem.tune.1** — [definitional] A native executable reads these environment
variables at start. Except for the two limits, none of them changes what the
program prints or returns.

| Variable | Effect | Rule or ADR |
|---|---|---|
| `AIL_MAX_MEMORY_MB` | Memory limit in megabytes; a positive whole number, else exit 2 | `run.limit.2`, `run.limit.4`, `run.limit.5`, ADR 0726 |
| `AIL_TIMEOUT_MS` | Wall-clock limit in milliseconds | `run.limit.1`, ADR 0726 |
| `AIL_THREADS` | Size of the task pool, 1 to 64; anything else is ignored | `native.task.1`, `conc.par.17`, ADR 0599 |
| `AIL_PARALLEL=0` | Runs `par for` and tensor regions in order | `conc.par.8` |
| `AIL_GC_STATS` | Before each sweep, live bytes and blocks per object kind on standard error | ADR 0564 |
| `AIL_GC_LOG=1` | After each stop of the collector, one line on standard error with the time each phase took, and the thread a long wait was for | ADR 1872 |
| `AIL_GC_GOAL_MB` | The least megabytes allocated between collections; a positive whole number, else exit 2 | `mem.gc.9`, ADR 1414 |
| `AIL_GC_GROWTH` | Heap growth in percent of the live bytes; a positive whole number, else exit 2 | `mem.gc.9`, ADR 1414 |
| `AIL_GC_BOUND` | `1`: with threads the floor less the live bytes, and at least half of it, is the least goal (`mem.gc.5`). Off by default | `mem.gc.5`, ADR 1560 |
| `AIL_GC_VERIFY` | `1` checks the heap at each collection; `LO,HI,STRIDE` also checks during allocation, and every allocation takes the counted, shared path | ADR 0943, ADR 0944 |
| `AIL_GC_HELPERS=0` | A process with one thread starts no threads to help the collector mark | ADR 1761 |
| `AIL_HUGE_PAGES=1` | On Linux, asks for transparent huge pages over the heap (`MADV_HUGEPAGE`): fewer TLB misses for random access to a large heap, possibly more resident memory. A file of 4 MiB or more that `fs.map` maps while it is set (`std.fs.36`) is asked for in 2 MiB pages too. No effect on macOS and Windows | #2079, ADR 1016 |
| `AIL_LEAK` | `1`, `json`, `all` or `all,json`: the leak report | `san.leak.3`, ADR 0969 |

```ail rules=mem.tune.1
fn main()
    mut n := 0
    for i in 1..101
        n += [i, i].len() * i
    print(n)                               # 10100, with or without AIL_GC_STATS or AIL_THREADS
```

The names are read by `compiler/rt/native/`; no other `AIL_` variable tunes
memory. The collector's constants (the heap goal's floor, slack and time
share, the 32 MB parallel-marking threshold) are not settings except as `mem.gc.9` says. *(ADR 0564, ADR 0726,
ADR 0943, ADR 0944, ADR 0969)*

## ADRs used

0012 (memory tracks), 0025 (memory model and atomics), 0060 (value
semantics), 0062 (second-class borrows), 0063 (use-site `ref`), 0066 and 0191
(unique types and `Drop`), 0106 (unsafe operations), 0192 (`ref` equality),
0288 (run limits), 0434 and 0435 (`std.mem`), 0562 to 0564 (native heap,
collector, trigger), 0599 (native threads), 0726 (native memory cap), 0923
(escape placement), 0943 and 0944 (allocation caches, parallel marking), 0969
(leak report).
