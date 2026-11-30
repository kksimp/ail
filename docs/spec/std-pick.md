# Standard library: `std.pick`

Chapter key: `std`

> **Status:** Drafted (ADR 1402). Written in AIL (`std/pick/pick.ail`).

Run whichever of several forms that give the same result is fastest on this machine
(`#1640`). A `Picker` is one site: the program holds it, the way it holds a `Breaker`.
The forms are ordinary functions of one type; the program says they are equal by writing
them, and `ail test` can check that on inputs of its own. The picker changes how long a run
takes and nothing else, as the pool does (`conc.par.1`).

## The module

**std.pick.1** — `pick` is in scope without `use` (`std.use.4`); `use std.pick` stays
valid. `pick.picker(forms) Picker` makes the choice for a site with `forms` forms, 2 to 16,
else it traps (`contract.req.1`). A `Picker` is shared between tasks freely. *(ADR 1402)*

```ail rules=std.pick.1
fn main()
    p := pick.picker(3)
    print("{p.forms} {p.runs()} {p.best()}")   # 3 0 0
```

**std.pick.2** — `p.run(forms)` takes a list of `fn() T`, one for each form the picker was
made for (else it traps), calls one and returns what it returned. In each round of 512
runs, the first `2 * forms` call the forms in turn, each timed on the monotonic clock
(`std.time.3`); the others call the form with the lowest mean over its last two timed
runs, the earliest of equals. A form not yet timed is slower than any that was. *(ADR 1402)*

```ail rules=std.pick.2
fn in_order(n int) int
    mut s := 0
    for i in 0..n
        s += i
    s

fn formula(n int) int
    n * (n - 1) / 2

fn main()
    p := pick.picker(2)
    mut total := 0
    for _ in 0..40
        total += p.run([|| in_order(1000), || formula(1000)])
    print(total)    # 19980000
    print(p.runs()) # 40
```

**std.pick.3** — A trap in a form records no time and is the trap of that form. A run that
is timed returns the form's value; the clock is read twice and no other work is added. The
forms of one picker must return equal values for equal captured inputs: the picker may call
any of them on any run, so a program whose forms differ gives a result that depends on the
machine. `ail test` and `ail sanitize` are where to check it. *(ADR 1402)*

```ail rules=std.pick.3
fn a(n int) int
    n + n

fn b(n int) int
    n * 2

fn main()
    p := pick.picker(2)
    for k in 1..6
        print(p.run([|| a(k), || b(k)]))   # 2 4 6 8 10, on every machine
```

**std.pick.4** — `p.runs()` is the number of runs so far and `p.best()` the form `run`
would call outside a timing run, 0 to `forms - 1`. Under `ail run --deterministic` and
`--schedule` no time passes, so every form measures the same and form 0 is always the one
that runs outside a timing run. *(ADR 1402)*

```ail rules=std.pick.4
fn one() int
    1

fn also_one() int
    1

fn main()
    p := pick.picker(2)
    for _ in 0..4
        p.run([|| one(), || also_one()])
    print("{p.runs()} {p.best() >= 0}")   # 4 true
```
