# A coat from data to picture

How a garment of `std.chains` ([spec](../spec/std-chains.md), [ADR 1803](../decisions/1803-std-chains.md)) gets onto
a mesh. Non-normative. `tools/job3d/cloth.ail` is the longer version, with long hair, and writes pictures;
`tools/job3d/coats.ail` times a crowd.

## The three things a garment is

1. **Chains.** `Garment(chains: 6, points: 3, length: ...)`: six chains round the hips, three points each. Every
   frame the program gives the roots (where each chain hangs) and each point's place at rest, in the world.
2. **A mesh with joints.** One joint for each link. Joint `j` of chain `c` is number `first + c * points + j`;
   `first` is where the garment's joints begin in the item's pose, after the body's own. A vertex between two chains
   and two rows is weighted to the four joints around it.
3. **The pose.** The item's pose holds the joints with no movement (identity for a mesh modelled in its rest shape),
   and `gfx3d.pose_chains` turns them in place. The places at rest given to `Chains.set` must be the mesh's own
   shape, moved by the item's `model()`.

## The program

```ail
use std.chains
use std.gfx3d
use std.gfx3d.render

COUNT := 6
POINTS := 3

## A coat's skirt: `COUNT` chains round a circle at the hips that widens
## downwards. Its roots and places at rest in the mesh's own space, and the
## mesh, whose joints begin at `first`.
fn skirt(first int, mut roots List[float], mut rest List[float]) gfx3d.Mesh
    for c in 0..COUNT
        a := 6.2831853 * c.to_float() / COUNT.to_float()
        roots.push(a.cos() * 0.2)
        roots.push(1.0)
        roots.push(a.sin() * 0.2)
        for p in 0..POINTS
            wide := 0.2 + 0.03 * (p + 1).to_float()
            rest.push(a.cos() * wide)
            rest.push(1.0 - 0.18 * (p + 1).to_float())
            rest.push(a.sin() * wide)
    across := COUNT * 4
    mut mesh := gfx3d.Mesh(positions: [], normals: [], indices: [])
    for row in 0..POINTS + 1
        for col in 0..across + 1
            at := col.to_float() / 4.0
            c := at.floor().to_int().min(COUNT - 1)
            side := at - c.to_float()
            next := (c + 1) % COUNT
            a := 6.2831853 * at / COUNT.to_float()
            wide := 0.2 + 0.03 * row.to_float()
            mesh.positions.push(a.cos() * wide)
            mesh.positions.push(1.0 - 0.18 * row.to_float())
            mesh.positions.push(a.sin() * wide)
            mesh.normals.push(a.cos())
            mesh.normals.push(0.0)
            mesh.normals.push(a.sin())
            # A row lies between the link above it and the link below it.
            above := (row - 1).max(0)
            below := row.min(POINTS - 1)
            mesh.joints.push(first + c * POINTS + above)
            mesh.joints.push(first + c * POINTS + below)
            mesh.joints.push(first + next * POINTS + above)
            mesh.joints.push(first + next * POINTS + below)
            mesh.weights.push((1.0 - side) * 0.5)
            mesh.weights.push((1.0 - side) * 0.5)
            mesh.weights.push(side * 0.5)
            mesh.weights.push(side * 0.5)
    for row in 0..POINTS
        for col in 0..across
            i := row * (across + 1) + col
            j := i + across + 1
            for corner in [i, j, i + 1, i + 1, j, j + 1, i, i + 1, j, i + 1, j + 1, j]
                mesh.indices.push(corner)
    mesh

## The numbers of `from`, three a place, moved by `place` into `to`.
fn placed(place gfx3d.Mat4, from List[float], mut to List[float])
    to.clear()
    m := place.m
    for k in 0..from.len() / 3
        x := from[k * 3]
        y := from[k * 3 + 1]
        z := from[k * 3 + 2]
        to.push(m[0] * x + m[4] * y + m[8] * z + m[12])
        to.push(m[1] * x + m[5] * y + m[9] * z + m[13])
        to.push(m[2] * x + m[6] * y + m[10] * z + m[14])

fn main() ! render.RenderError
    mut r := render.software()
    mut roots := List[float]()
    mut rest := List[float]()
    # Joint 0 is the body's; the coat's begin at 1.
    worn := r.add_mesh(skirt(1, mut roots, mut rest))
    mut cloth := chains.chains()
    long := (0.18 * 0.18 + 0.03 * 0.03).sqrt()
    coat := cloth.add(chains.Garment(chains: COUNT, points: POINTS, length: long, linked: true, ring: true))
    mut at_roots := List[float]()
    mut at_rest := List[float]()
    for f in 0..90
        t := f.to_float() / 60.0
        x := t.min(1.0) * 1.4
        mut item := gfx3d.Instance(mesh: worn, at: gfx3d.v3(x, 0.0, 0.0), color: 0x34506b)
        item.pose = [gfx3d.identity() for _ in 0..1 + COUNT * POINTS]
        place := item.model()
        placed(place, roots, mut at_roots)
        placed(place, rest, mut at_rest)
        # Two legs, hip to knee: the ends of each capsule, then its two radii.
        legs := [x - 0.07, 0.95, 0.0, x - 0.07, 0.45, 0.0, 0.1, 0.08, x + 0.07, 0.95, 0.0, x + 0.07, 0.45, 0.0, 0.1, 0.08]
        cloth.set(coat, at_roots, at_rest, bodies: legs)
        mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(1.2, 1.0, 2.6), gfx3d.v3(0.7, 0.75, 0.0), 45.0, 1.5), [], 0x9db4c8)
        scene.time = t
        scene.wind = gfx3d.v3(0.3, 0.0, 0.2)
        # Near the camera it is worked out in full; `fade` gives the share to show.
        share := cloth.fade(coat, chains.FULL, 1.0 / 60.0)
        cloth.step(1.0 / 60.0, scene.air(1.0))
        gfx3d.pose_chains(cloth, coat, mut item.pose, 1, place: place, mix: share)
        scene.items.push(item)
        if f == 89
            picture := r.render(scene, 480, 320)?
            print("{picture.width} by {picture.height}")
```

## On a body that moves its joints

The program above hangs the coat on an item that moves as one piece. A character's hips and legs move on their own,
and the coat must leave the body with no crease. `std.gfx3d.wear` (std.gfx3d.134) does that part: it works out where
the body's joints take each place of the coat, blended as the cloth's own vertices are, gives the chains their roots,
places at rest and legs, and writes the joints. A game gives it the coat as the body alone bends it, and one
capsule for each leg.

```ail
use std.chains
use std.gfx3d
use std.gfx3d.render
use std.gfx3d.wear

COUNT := 6
POINTS := 3
# The body: 0 the hips, 1 and 2 the legs. The coat's joints come after.
FIRST := 3

## The coat below the hips, four columns from chain to chain and four rows
## from joint to joint. `chained` weights it to the chains' joints, each row
## between the joint above it and the one below; otherwise to the body's, as it
## was before it had chains.
fn coat(chained bool) gfx3d.Mesh
    across := COUNT * 4
    mut mesh := gfx3d.Mesh(positions: [], normals: [], indices: [])
    for row in 0..POINTS * 4 + 1
        down := row.to_float() / 4.0
        for col in 0..across + 1
            at := col.to_float() / 4.0
            a := 6.2831853 * at / COUNT.to_float()
            wide := 0.17 + 0.02 * down
            x := a.cos() * wide
            mesh.positions.extend([x, 1.0 - 0.18 * down, a.sin() * wide])
            mesh.normals.extend([a.cos(), 0.0, a.sin()])
            if chained
                c := at.floor().to_int().min(COUNT - 1)
                next := (c + 1) % COUNT
                side := at - c.to_float()
                j := down.floor().to_int().min(POINTS - 1)
                k := (j + 1).min(POINTS - 1)
                low := if k == j then 0.0 else down - j.to_float()
                here := FIRST + c * POINTS
                there := FIRST + next * POINTS
                mesh.joints.extend([here + j, here + k, there + j, there + k])
                mesh.weights.extend([(1.0 - side) * (1.0 - low), (1.0 - side) * low, side * (1.0 - low), side * low])
            else
                leg := 0.1 + down * 0.1
                right := (0.5 + x / 0.16).max(0.0).min(1.0)
                mesh.joints.extend([0, 1, 2, 0])
                mesh.weights.extend([1.0 - leg, leg * right, leg * (1.0 - right), 0.0])
    for row in 0..POINTS * 4
        for col in 0..across
            i := row * (across + 1) + col
            j := i + across + 1
            for corner in [i, j, i + 1, i + 1, j, j + 1, i, i + 1, j, i + 1, j + 1, j]
                mesh.indices.push(corner)
    mesh

## A leg swung forward by `a` about the hip at `x`.
fn hip(a float, x float) gfx3d.Mat4
    to := gfx3d.Instance(mesh: 0, at: gfx3d.v3(x, 0.95, 0.0), color: 0, pitch: a).model()
    from := gfx3d.Instance(mesh: 0, at: gfx3d.v3(0.0 - x, -0.95, 0.0), color: 0).model()
    to.mul(from)

fn main() ! render.RenderError
    mut r := render.software()
    worn := r.add_mesh(coat(true))
    leg := r.add_mesh(gfx3d.box(0.11, 0.9, 0.11))
    # Where the chains hang and their places at rest, on the mesh as it was
    # made. Chains 1 and 2 hang in front of the two legs, 4 and 5 behind.
    mut roots := List[float]()
    mut rest := List[float]()
    for c in 0..COUNT
        a := 6.2831853 * c.to_float() / COUNT.to_float()
        roots.extend([a.cos() * 0.17, 1.0, a.sin() * 0.17])
        for p in 0..POINTS
            wide := 0.17 + 0.02 * (p + 1).to_float()
            rest.extend([a.cos() * wide, 1.0 - 0.18 * (p + 1).to_float(), a.sin() * wide])
    # A capsule for each leg, from the hip to below the hem.
    legs := [
        wear.Limb(joint: 1, from: gfx3d.v3(0.08, 0.92, 0.0), to: gfx3d.v3(0.08, 0.36, 0.0), wide: 0.09, narrow: 0.075),
        wear.Limb(joint: 2, from: gfx3d.v3(-0.08, 0.92, 0.0), to: gfx3d.v3(-0.08, 0.36, 0.0), wide: 0.09, narrow: 0.075),
    ]
    mut cloth := chains.chains()
    long := (0.18 * 0.18 + 0.02 * 0.02).sqrt()
    # `between` keeps the cloth from one chain to the next out of the legs too.
    garment := chains.Garment(chains: COUNT, points: POINTS, length: long, linked: true, ring: true, between: 3)
    mut skirt := wear.worn(mut cloth, garment, coat(false), roots, rest, FIRST, limbs: legs)
    for f in 0..90
        t := f.to_float() / 60.0
        stride := (t * 7.0).sin() * 0.45
        mut item := gfx3d.Instance(mesh: worn, at: gfx3d.v3(0.0, 0.0, t * 1.4), color: 0x34506b)
        item.pose = [gfx3d.identity(), hip(stride, 0.08), hip(0.0 - stride, -0.08)]
        eye := gfx3d.v3(2.0, 0.9, t * 1.4 + 0.9)
        mut scene := gfx3d.scene(gfx3d.camera(eye, gfx3d.v3(0.0, 0.65, t * 1.4), 35.0, 1.5), [], 0x9db4c8)
        scene.time = t
        # Before the step where the body has the coat, after it the joints.
        skirt.hang(mut cloth, item.pose, place: item.model())
        share := cloth.fade(skirt.id, chains.FULL, 1.0 / 60.0)
        cloth.step(1.0 / 60.0, scene.air(1.0))
        skirt.bend(cloth, mut item.pose, mix: share)
        for side in [1.0, -1.0]
            scene.items.push(gfx3d.Instance(
                mesh: leg,
                at: gfx3d.v3(side * 0.08, 0.95 - (stride * side).cos() * 0.45, t * 1.4 - (stride * side).sin() * 0.45),
                color: 0x2a2a30,
                pitch: stride * side,
            ))
        scene.items.push(item)
        if f == 89
            picture := r.render(scene, 480, 320)?
            print("{picture.width} by {picture.height}")
```

- **Capsules alone are not enough.** They keep the chains out of a leg that steps forward, but the cloth between two
  chains still cut 60 mm into it. With `between: 3` nothing was in the legs up to a stride of 34 degrees to each side
  (tests/cases/std_gfx3d_wear.ail). `bend` then puts the middle of each link out of the limbs too, where a raised knee
  stands. Give each leg a thigh and a shin: nothing was more than 2 mm in at a walk, a jog or a run of 57 degrees.
- **For a coat open in front give `worn` its `past`:** how far the cloth goes on beyond the outer chain, as a share of
  the way between two chains, 0.35 for a third. Without it the front edges swing into the legs.
- **Set the upper edge of a lining well inside the coat.** One that lies close under the cloth comes through it.
- **Hang a chain in front of each leg and behind it**, and let the capsule reach below the hem, by a second one on the
  shin for a long coat. Cloth slips under the end of a capsule that stops above it.
- **A capsule a little thicker than the leg** (1 to 2 cm) keeps the cloth's flat triangles off it.
- **Weights:** a vertex on a row of joints belongs whole to that joint; between two rows it goes from one to the
  other; the hem goes with the last joint. Above the top row the coat keeps the body's own weights.
- **`length` and `lengths` are in the world:** times the item's size, when that is not 1.
- **Cost:** on one cloud core, a coat of 6 x 3 with a thigh and a shin to each leg, a frame: `hang` 5 us, the step 8 us,
  `bend` 7 us.

## What to choose

| Garment | chains x points | `keep` | `hold` | Flags |
|---|---|---|---|---|
| Coat or skirt round the hips | 6 x 3 | 0.90 | 0.02 | `linked`, `ring` |
| Cape from the shoulders | 4 x 5 | 0.94 | 0.002 | `linked` |
| Long hair | 13 x 5 | 0.94 | 0.01 | `linked` |
| Rope or washing line | 1 x 10 | 0.90 | 0 | `tied`, a large `reach` |

- `hold` pulls a point back to its place at rest 120 times a second, so small numbers are strong: 0.02 keeps a coat
  in shape, 0.002 lets a cape stream in wind.
- `reaches` gives each point down a chain its own limit: small at the hips, large at the hem.
- Indoors set `Garment.wind` to 0 instead of making a second `Air`.
- Far away: `fade(id, chains.ASLEEP, dt)` every frame, and once it gives 0 the figure may be drawn with a mesh that
  has no garment joints. Coming back: `fade(id, chains.FULL, dt)` from the frame the near mesh is drawn again.
  `chains.LIGHT` in between costs less than half.
- A character put somewhere else needs nothing: a root that moves more than `jump` (1 m) in a frame starts the
  garment at rest there.

## Cost

On one cloud x86-64 core, `tools/job3d/coats.ail`: 200 coats of 18 points with two legs each 0.47 ms a frame at
60 frames a second (two steps a frame), 0.26 ms with no legs, 0.20 ms with `LIGHT`, 0.61 ms `linked`. `set` for
the same 200 is 0.08 ms.
