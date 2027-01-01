# Standard library: `std.chains`

Chapter key: `std`

> **Status:** Drafted (ADR 1803). Written in AIL (`std/chains/chains.ail`).

Chains of points that hang, lag behind, swing past and catch wind: coats,
capes, skirts, long hair, ropes and washing lines. Numbers in and numbers out:
the module knows nothing of pictures. `gfx3d.pose_chains` turns its points
into the joints of a mesh (std.gfx3d.97). Lengths are metres, times seconds.

## The module

**std.chains.1** — `use std.chains`. `chains.chains()` is an empty `Chains`,
which holds every garment of a scene in flat lists of numbers. `add(garment)`
gives the garment's number; `remove(id)` takes it away, and a later `add` of
the same shape (chains, points, bodies) gets its number and room again.
`has(id)`, `len()` (the numbers in use, removed ones included) and
`shape(id)` (chains, points; 0 and 0 for none) ask about it. A call with a
number that names no garment does nothing. *(ADR 1803)*

```ail rules=std.chains.1
use std.chains

fn main()
    mut cloth := chains.chains()
    coat := cloth.add(chains.Garment(chains: 6, points: 3, length: 0.18))
    n, p := cloth.shape(coat)
    print("{coat} {n} {p} {cloth.has(coat)}")   # 0 6 3 true
```

**std.chains.2** — A `Garment` has `chains` chains side by side, each of
`points` points below a root. Every frame `set(id, roots, rest, bodies = [])`
says where it is: `roots` has three numbers for each chain, where it hangs;
`rest` three for each point, chain by chain and in a chain from the top,
where the point would be with no movement; `bodies` eight for each capsule it
lies against (std.chains.6). Numbers that are missing leave what was there.
`point(id, c, p)` is where point `p` of chain `c` is; `Chains.now`, `rest` and
`roots` are the lists themselves, a garment's part beginning at point
`first(id)` and chain `first_root(id)`. *(ADR 1803)*

**std.chains.3** — `step(dt, air)` moves every garment on by `dt` seconds. In
a step a point keeps the share `keep` of its speed, falls by `air`'s gravity
(`gx`, `gy` -9.8, `gz`), goes the share `hold` of the way back to its place
at rest, and is never farther from that place than `reach`, or than its entry
of `reaches` when that has `points` numbers. A garment's first step, and its
first after `reset(id)`, puts it at rest. With no wind and nothing moving it
stays at rest. *(ADR 1803)*

**std.chains.4** — A point is `length` from the one above it, or its entry of
`lengths` when that has `points` numbers, top first. Lengths are put right
last in a step, after bodies, so cloth does not stretch: they hold to a
millimetre. *(ADR 1803)*

**std.chains.5** — A step is `chains.STEP` long (1/120 s) whatever the frames
are; what is left of `dt` is kept for the next call. One call takes at most
`chains.STEPS_MOST` (4) steps, and time beyond them is dropped. What `set`
gave is spread over a call's steps, from where it was the frame before to
where it is now. With more than 120 frames a second some calls take no step, and
the next step has what all the frames since gave. So a garment moves alike at 30 and at 60 frames a second, to
a centimetre after a second of walking. *(ADR 1803)*

**std.chains.6** — A body is a capsule: the two ends of its middle line, then
its radius at each end, eight numbers. A point inside one is pushed out, but
never farther from the middle line than the point's place at rest is: cloth
posed close to a leg stays there, and a body thicker than the garment is wide
moves nothing. Since lengths come last (std.chains.4), a point may be up to
5 mm inside a body. A garment takes at most `Garment.bodies` (8) of them;
more are left out. *(ADR 1803)*

**std.chains.7** — With `linked`, neighbouring chains keep the distance their
places at rest have, point for point; with `ring` also the last chain and the
first, as in a skirt. Each chain's lengths are put right after that.
*(ADR 1803)*

**std.chains.8** — A garment feels its wearer's movement up to `free` metres
a second (1.5) in full. Of what goes beyond, it is taken along for the share
`follow` (0.8) and feels the rest: a walker's hem trails as in still air, and
a runner's trails more than a walker's and does not stream out flat. A root
that moves farther than `jump` (1 m) in one frame was put elsewhere: the
garment is at rest there. *(ADR 1803)*

**std.chains.9** — `Air` is the wind's speed in metres a second (`wx`, `wy`,
`wz`) and gravity. A point is pushed by `Garment.wind` (2.0) metres a second
squared for each metre a second of wind, 0 for someone indoors, times
`1 - gust + gust * sin(speed * time - ripple * d)`: `d` is how far the
chain's root lies along the wind's level direction, and `gust` 0.35, `speed`
2.5 and `ripple` 1.5 are the gust of std.gfx3d.42. A place or a number of
`air` that is no number puts the garment at rest instead of spreading.
*(ADR 1803)*

**std.chains.10** — `effort(id, level)` says how much of a garment is worked
out: `chains.FULL`; `chains.LIGHT`, one step a call and no bodies;
`chains.ASLEEP`, not stepped. One that wakes starts at rest. *(ADR 1803)*

**std.chains.11** — `fade(id, level, dt, over = 0.25) float` changes the level
with nothing that jumps, called once a frame, and gives the share of the
garment's movement to show, which a writer of joints takes as its `mix`. The
share runs to 1 for `FULL` and `LIGHT` and to 0 for `ASLEEP` in `over`
seconds. A garment sent to sleep is stepped until its share is 0; one that
wakes starts at rest with share 0. At share 0 the joints are as with no
chains, so the mesh may then be changed for one without those joints. 0 for
a number that names no garment. *(ADR 1803)*

```ail rules=std.chains.11
use std.chains

fn main()
    mut cloth := chains.chains()
    coat := cloth.add(chains.Garment(chains: 1, points: 2))
    a := cloth.fade(coat, chains.ASLEEP, 0.125)
    b := cloth.fade(coat, chains.ASLEEP, 0.125)
    c := cloth.fade(coat, chains.FULL, 0.125)
    print("{a} {b} {c}")   # 0.5 0.0 0.5
```

**std.chains.12** — With `tied`, the last point of each chain is held at its
place at rest, and the lengths are put right from that end and from the root
in turn: a washing line, a rope between two posts. A chain shorter than the
way between its ends is stretched at its lower end. *(ADR 1803)*

```ail rules=std.chains.12
use std.chains

fn main()
    mut cloth := chains.chains()
    rope := cloth.add(chains.Garment(chains: 1, points: 2, length: 0.6, hold: 0.0, reach: 9.0, tied: true))
    for _ in 0..120
        cloth.set(rope, [0.0, 2.0, 0.0], [0.5, 2.0, 0.0, 1.0, 2.0, 0.0])
        cloth.step(1.0 / 60.0, chains.Air())
    x, y, _ := cloth.point(rope, 0, 1)
    _, sag, _ := cloth.point(rope, 0, 0)
    print("{x} {y} {sag < 1.9}")   # 1.0 2.0 true
```

**std.chains.13** — In a `linked` garment with bodies, `Garment.between` (0)
places on the way from each point to its neighbour in the next chain, evenly
spaced, are kept out of the bodies as well. One that is inside goes towards
where it is at rest until it is out, or there, and takes the two points with
it by how near it is to each. It is done after the distances of std.chains.7
and before the lengths. *(ADR 1843)*

```ail rules=std.chains.13
use std.chains

fn main()
    # Two chains 40 cm apart, and a post that comes at the cloth between them.
    mut deep := List[bool]()
    for places in [0, 3]
        mut cloth := chains.chains()
        flag := cloth.add(chains.Garment(chains: 2, points: 1, length: 0.5, linked: true, between: places))
        for f in 0..60
            z := -0.3 + f.to_float() * 0.005
            post := [0.2, 0.0, z, 0.2, 2.0, z, 0.1, 0.1]
            cloth.set(flag, [0.0, 1.0, 0.0, 0.4, 1.0, 0.0], [0.0, 0.5, 0.0, 0.4, 0.5, 0.0], bodies: post)
            cloth.step(1.0 / 60.0, chains.Air(wz: -4.0))
        _, _, a := cloth.point(flag, 0, 0)
        deep.push(a < -0.01)
    print("{deep}")   # [true, false]
```
