# Standard library: `std.sched`

Chapter key: `std`

> **Status:** Drafted, experimental for 0.3 (ADR 1471). Written in AIL (`std/sched/sched.ail`).

The machine's compute units and a learned split of one site's rows between them (`#2065`). A unit is a class of CPU
cores, a GPU or the Neural Engine. A `Split` is one site whose rows can run on several units at the same time, such as a
product whose rows the GPU and the CPU's performance cores share. It starts from shares the program declares and learns
from the times of the work it does anyway; it moves to another placement only when that is measured faster. The program
runs the rows; the split only says how many go where. `std.pick` chooses among forms on one unit; a split chooses the
units.

Costs measured beside each other include what one unit takes from another's bandwidth on a shared bus, so a split that
slows itself down is dropped with no bus model. The margin keeps the split from swinging between near-equal placements,
and the probe budget keeps a quiet machine at the declared placement.

## The module

**std.sched.1** — `sched.units()` is `cpu.fast` (the default pool's cores), then `cpu.slow` when there is a
spare pool (`conc.par.28`); `sched.unit(name, kind, lanes, domain)` declares a device. `lanes` below 1 traps. `sched` is
in scope without `use`. *(ADR 1471)*

```ail rules=std.sched.1
fn main()
    print(sched.units()[0].name)   # cpu.fast
    g := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    print(g.domain.name())   # Shared
```

**std.sched.2** — `sched.split(units, shares)`: 2 to 8 units, one share each, none negative, not all 0, else it
traps; shares are normalised. With one share above 0, every row starts on that unit; a unit with share 0 is not in the
split. *(ADR 1471)*

```ail rules=std.sched.2
fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [3.0, 1.0])
    print("{s.shares()[0]} {s.placement()}")   # 0.75 -1
```

**std.sched.3** — `s.plan(n, align)` is each unit's rows, summing to `n`: its share rounded to a multiple of
`align`, the last unit with a share taking the rest. Each `plan` is followed by one `done`. *(ADR 1471)*

```ail rules=std.sched.3
fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [3.0, 1.0])
    rows := s.plan(100, 8)
    print("{rows[0]} {rows[1]}")   # 72 28
    s.done(rows, [0, 0])
```

**std.sched.4** — `s.done(rows, ns)`: `ns[i]` is nanoseconds from the job's start to unit `i`'s rows done. Each
cost a row (beside others, or alone) moves a quarter of the way to `ns[i] / rows[i]`; zeros are skipped. Split shares
then follow the rates. *(ADR 1471)*

```ail rules=std.sched.4
fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [1.0, 1.0])
    rows := s.plan(400, 1)     # 200 200
    s.done(rows, [200, 600])   # 1 and 3 ns a row
    print("{s.cost(1, true)} {s.shares()[0]:.2}")   # 3.0 0.75
```

**std.sched.5** — The split, or one unit alone, runs: whichever is predicted fastest by more than the margin (5%).
An unmeasured placement is probed with a real job within the budget (0.5% of the site's time), the split with one
large enough to be cut; drift over a quarter re-probes. `s.tune(budget, margin)`. *(ADR 1471)*

```ail rules=std.sched.5
fn ns(rows int, cost float) int
    (rows.to_float() * cost).to_int()

fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [3.0, 1.0])
    for _ in 0..3000
        r := s.plan(4096, 32)
        both := r[0] > 0 and r[1] > 0
        # The bus slows both when they run beside each other.
        s.done(r, [ns(r[0], if both then 1.2 else 0.8), ns(r[1], if both then 4.0 else 2.0)])
    print(s.placement())   # 0: unit 0 alone beats the split
```

**std.sched.6** — `s.placement()` is -1 for the split, `k` for unit `k` alone; `s.cost(i, beside)` is ns a row,
-1.0 unmeasured; `s.shares()`, `s.runs()`. *(ADR 1471)*

```ail rules=std.sched.6
fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [1.0, 0.0])
    rows := s.plan(64, 8)
    s.done(rows, [640, 0])
    print("{s.placement()} {rows[0]} {s.runs()} {s.cost(0, false)}")   # 0 64 1 10.0
```

**std.sched.7** — A split never changes a result: splitting rows states the units give equal rows (`conc.par.1`).
Under `--deterministic` no time passes and the declared shares stay. *(ADR 1471)*

```ail rules=std.sched.7
fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [1.0, 1.0])
    for _ in 0..10
        s.done(s.plan(10, 1), [0, 0])
    print(s.plan(10, 1))   # [5, 5]
```

**std.sched.8** — Tasks may share a split. One probe runs at a time; it ends at the first `done` with its rows.
Units are not reserved. *(ADR 1471)*

```ail rules=std.sched.8
fn job(s sched.Split) int
    rows := s.plan(64, 8)
    s.done(rows, [0, 0])
    rows[0] + rows[1]

fn main()
    c := sched.units()[0]
    s := sched.split([c, c], [1.0, 3.0])
    rs := TaskGroup[int]()
    for _ in 0..8
        rs.add(spawn job(s))
    mut sum := 0
    for t in rs.wait_all() else []
        sum += t
    print("{sum} {s.runs()}")   # 512 8
```
