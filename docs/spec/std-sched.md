# Standard library: `std.sched`

Chapter key: `std`

> **Status:** Drafted, experimental for 0.3 (ADR 1471). Written in AIL (`std/sched/sched.ail`).

The machine's compute units and a learned split of one site's rows between them (`#2065`). A unit is a class of CPU
cores, a GPU or the Neural Engine. A `Split` is one site whose rows can run on several units at the same time, such as a
product whose rows the GPU and the CPU's performance cores share. It starts from shares the program declares and learns
from the times of the work it does anyway; it moves to another placement only when that is measured faster. The program
runs the rows; the split only says how many go where. `std.pick` chooses among forms on one unit; a split chooses the
units.

## The module

**std.sched.1** — `sched` is in scope without `use` (`std.use.4`); `use std.sched` stays valid. `sched.units()` is the
CPU classes: `cpu.fast`, the cores of the default pool (`task.cores_fast()`), then `cpu.slow`, the spare pool's cores,
on a machine with a spare pool (`task.spare_threads() > 0`, `conc.par.28`). `sched.unit(name, kind, lanes, domain)`
declares another unit, such as a GPU the program opened. A `Unit` has `name`, `kind` (`Kind.Cpu`, `Kind.Gpu`,
`Kind.Neural`), `lanes` (cores of a class, 1 for a device; at least 1, else it traps) and `domain`: `Domain.Shared`
units read the same memory over one bus, so one running beside another can slow it; a `Domain.Discrete` unit has memory
of its own. Every CPU class is `Shared`. *(ADR 1471)*

```ail rules=std.sched.1
fn main()
    us := sched.units()
    print(us[0].name)                         # cpu.fast
    print(us.len() == 1 or us[1].name == "cpu.slow")   # true
    g := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    print("{g.name} {g.lanes} {g.domain.name()}")      # gpu 1 Shared
```

**std.sched.2** — `sched.split(units, shares)` makes the split of a site between 2 to 8 units with declared shares, one
a unit, none negative and not all 0, else it traps. The shares are normalised to sum 1. With two or more shares above
0, rows are split between those units at first; with one, every row runs on that unit at first. A unit with a share of
0 is not in the split; it can still be chosen alone (`std.sched.5`). A split is shared between tasks freely: its state
is behind a `Mutex`. *(ADR 1471)*

```ail rules=std.sched.2
fn main()
    gpu := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    s := sched.split([gpu, sched.units()[0]], [3.0, 1.0])
    sh := s.shares()
    print("{sh[0]} {sh[1]} {s.placement()}")   # 0.75 0.25 -1
```

**std.sched.3** — `s.plan(n, align)` is the rows each unit runs for a job of `n` rows, in the order of the units,
summing to `n`. Each unit's part is its share of `n` rounded to the nearest multiple of `align`, except the last unit
with a share, which takes what is left; a unit with no share gets 0. `n` is not negative and `align` at least 1, else
it traps. Every `plan` is followed by one `done` with the rows it gave. *(ADR 1471)*

```ail rules=std.sched.3
fn main()
    a := sched.unit("a", sched.Kind.Gpu, 1, sched.Domain.Shared)
    b := sched.unit("b", sched.Kind.Cpu, 4, sched.Domain.Shared)
    s := sched.split([a, b], [3.0, 1.0])
    rows := s.plan(100, 8)
    print("{rows[0]} {rows[1]}")   # 72 28
    s.done(rows, [0, 0])
```

**std.sched.4** — `s.done(rows, ns)` records a job: `rows` as `plan` gave them and `ns[i]`, the nanoseconds from the
job's start until unit `i`'s rows were done (one entry a unit, else it traps). When two or more units had rows, each
unit's cost a row beside the others moves a quarter of the way to `ns[i] / rows[i]`; when one unit had every row, its
cost alone does. A cost's first time is taken as it is. Units with no rows or no time are skipped, and a job whose
units all report 0 changes nothing. After a split job the shares become proportional to each unit's rate beside the
others (1 / cost), so the units are predicted to finish together. Costs measured beside each other include what one
unit takes from another's bandwidth on a shared bus. *(ADR 1471)*

```ail rules=std.sched.4
fn main()
    a := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    b := sched.unit("cpu", sched.Kind.Cpu, 4, sched.Domain.Shared)
    s := sched.split([a, b], [1.0, 1.0])
    rows := s.plan(400, 1)                # 200 200
    s.done(rows, [200, 600])              # 1 ns a row on a, 3 on b
    sh := s.shares()
    print("{s.cost(0, true)} {s.cost(1, true)}")   # 1.0 3.0
    print("{sh[0]:.2} {sh[1]:.2}")                 # 0.75 0.25
```

**std.sched.5** — A split has one placement in use: the split itself, or every row on one unit. A row's predicted cost
is `1 / (sum of the rates beside)` for the split and the cost alone for one unit. After each `done` the split moves to
the placement predicted fastest when that beats the one in use by more than the margin (5%), so it does not swing
between near-equal placements. A placement not measured yet is probed: one `plan` gives it the job's rows and the result
is used. A probe starts only when the placement in use was measured and the time probes lost against it, counting the
new probe at twice the job's predicted time, stays within the budget, 0.5% of the time the site has run. When the
placement in use drifts by more than a quarter from its cost when chosen, every other placement is probed again under
the same budget. `s.tune(budget, margin)` sets both, each a fraction from 0 to 1 (else it traps); a budget of 0 never
probes. *(ADR 1471)*

```ail rules=std.sched.5
fn main()
    a := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    b := sched.unit("cpu", sched.Kind.Cpu, 4, sched.Domain.Shared)
    s := sched.split([a, b], [3.0, 1.0])
    for _ in 0..3000
        rows := s.plan(4096, 32)
        # Beside each other the bus slows both: 1.2 and 4.0 ns a row; alone 0.8 and 2.0.
        split := rows[0] > 0 and rows[1] > 0
        ns0 := (rows[0].to_float() * (if split then 1.2 else 0.8)).to_int()
        ns1 := (rows[1].to_float() * (if split then 4.0 else 2.0)).to_int()
        s.done(rows, [ns0, ns1])
    print(s.placement())   # 0: the GPU alone beats the split
```

**std.sched.6** — `s.placement()` is -1 when rows are split and `k` when every row runs on unit `k`; `s.shares()` the
split's shares, summing to 1; `s.cost(i, beside)` the nanoseconds a row of unit `i` beside the others (`true`) or alone
(`false`), -1.0 before it was measured (`i` a unit of the split, else it traps); `s.runs()` how many times `plan` was
called. A program reads them to choose roles or to report. *(ADR 1471)*

```ail rules=std.sched.6
fn main()
    a := sched.unit("gpu", sched.Kind.Gpu, 1, sched.Domain.Shared)
    s := sched.split([a, sched.units()[0]], [1.0, 0.0])
    print("{s.placement()} {s.runs()} {s.cost(0, false)}")   # 0 0 -1.0
    rows := s.plan(64, 8)
    s.done(rows, [640, 0])
    print("{rows[0]} {rows[1]} {s.runs()} {s.cost(0, false)}")   # 64 0 1 10.0
```

**std.sched.7** — The split changes which unit computes which rows and how long a job takes, nothing else: the program
states that each unit's rows are equal to the others' by giving them to a split (`conc.par.1`). Where they are not (a
GPU kernel with other rounding), the result depends on the machine and the program owns the check. Under
`ail run --deterministic` and `--schedule` time does not pass, every `done` reports 0, and the declared shares stay.
*(ADR 1471)*

```ail rules=std.sched.7
fn main()
    a := sched.unit("a", sched.Kind.Cpu, 1, sched.Domain.Shared)
    b := sched.unit("b", sched.Kind.Cpu, 1, sched.Domain.Shared)
    s := sched.split([a, b], [1.0, 1.0])
    for _ in 0..10
        rows := s.plan(10, 1)
        s.done(rows, [0, 0])
    rows := s.plan(10, 1)
    print("{rows[0]} {rows[1]}")   # 5 5
```

**std.sched.8** — Several tasks may plan and record on one split at once. A probe belongs to the `plan` that started
it and ends at the first `done` whose rows have the probe's placement; at most one probe runs at a time. Units are not
reserved: two jobs planned at once may both give rows to one unit, and their times then include each other. *(ADR 1471)*

```ail rules=std.sched.8
fn job(s sched.Split) int
    rows := s.plan(64, 8)
    s.done(rows, [0, 0])
    rows[0] + rows[1]

fn main()
    a := sched.unit("a", sched.Kind.Cpu, 1, sched.Domain.Shared)
    b := sched.unit("b", sched.Kind.Cpu, 1, sched.Domain.Shared)
    s := sched.split([a, b], [1.0, 3.0])
    rs := TaskGroup[int]()
    for _ in 0..8
        rs.add(spawn job(s))
    totals := rs.wait_all() else []
    mut sum := 0
    for t in totals
        sum += t
    print("{sum} {s.runs()}")   # 512 8
```
