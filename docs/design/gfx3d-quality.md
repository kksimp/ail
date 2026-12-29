# Choose quality for a player's machine

Non-normative. For a game made with `std.gfx3d`. The rules are std.gfx3d.146 (levels), std.gfx3d.147 and .150 (choosing one),
std.gfx3d.133 (a smaller picture) and std.gfx3d.107 and .148 (late frames) in [std-gfx3d.md](../spec/std-gfx3d.md).

1. **Build the scene at its best.** Turn on everything you want on the strongest computer.
2. **Behind the loading screen, once:** let `level_for` find the best level this computer draws in time. Save it.
3. **While playing:** let the budget make the picture smaller, then the detail coarser, when frames run late.
4. **In the menu:** show the level by its name. What the player picks wins over what was measured.

## A whole program

It opens no window, so it runs anywhere. In a game the last loop is the frame loop.

```ail
use std.fs
use std.gfx3d
use std.gfx3d.detail
use std.gfx3d.render
use std.time

SAVED := "quality.txt"

## The game's scene with everything it can have.
fn at_its_best(cube int) gfx3d.Scene
    eye := gfx3d.v3(0.0, 2.0, 8.0)
    centre := gfx3d.v3(0.0, 0.0, 0.0)
    mut scene := gfx3d.scene(
        gfx3d.camera(eye, centre, 50.0, 16.0 / 9.0),
        [gfx3d.Instance(mesh: cube, at: centre, color: 0xff8040)],
        0x203040,
    )
    scene.light.shadows = true
    scene.occlusion = gfx3d.Occlusion()
    scene.bloom = gfx3d.Bloom()
    scene

## The level saved for this card and window, else the one measured now.
fn chosen(mut r render.Renderer, best gfx3d.Scene, w int, h int) gfx3d.Level ! render.RenderError
    here := "{r.card()} {w}x{h}"
    lines := (fs.read_text(SAVED) else "").lines()
    levels := gfx3d.level_steps()
    if lines.len() == 2 and lines[1] == here
        for level in levels
            if "{level.name} {level.drawn}" == lines[0]
                return level
    mut scenes := List[gfx3d.Scene]()
    for level in levels
        mut scene := best
        scene.at_level(level)
        scenes.push(scene)
    r.prepare_all(scenes, w, h)?
    level := levels[r.level_for(scenes, w, h, 16.7)?]
    fs.write_text(SAVED, "{level.name} {level.drawn}\n{here}\n") else err
        print("the level is measured again next time: {err}")
    level

fn main() ! render.RenderError
    w := 640
    h := 360
    mut r := render.open()
    cube := r.add_mesh(gfx3d.box(1.0, 1.0, 1.0))
    r.prepare_shrinks([1.25, 1.5, 2.0])
    best := at_its_best(cube)
    level := chosen(mut r, best, w, h)?
    print("{level.name} drawn {level.drawn} times smaller on {r.card()}")

    # Once for a scene, since some of it multiplies.
    mut scene := best
    scene.at_level(level)
    asked := scene.quality
    r.prepare(scene, w, h)?

    mut budget := detail.detail()
    budget.pace(16.7)
    # No larger picture than the level draws.
    budget.set_sizes([f for f in [1.0, 1.25, 1.5, 2.0] if f >= level.drawn])
    mut before := time.mono_ns()
    for _ in 0..10
        scene.quality = asked * budget.quality()
        scene.shrink = budget.shrink()
        _ := r.render_enlarged(scene, w, h, w, h)?
        now := time.mono_ns()
        budget.spent((now - before).to_float() / 1.0e6)
        before = now
    if budget.at_least()
        print("too slow even so: offer a lower level, or 30 frames a second")
```

What to get right:

- **Name the sizes before preparing.** `low` is drawn 1.5 times smaller each way, and `level_steps()` also has `high` at
  1.25 and `medium` at 1.25 and 1.5. Without `prepare_shrinks` they are drawn at full size, and `level_for` measures that.
- **Give `level_for` a busy view**: the square with the crowd and the grass, not the menu. It keeps 0.3 of the frame time
  free for busier moments and the game's own work.
- **An item that joins later** takes `item.at_level(level)`.
- **Surroundings the game draws itself** (std.gfx3d.136): give `refresh_environment` the `reach` in `level.live_reach`.
  At 0 draw them once while loading. What they cost in play is not in what `level_for` measures.
- **Give `spent` the time of the work** when you know it, as `work_ms`. In a window the time between frames follows the
  screen, and only the work says how much room is left.
- **Another level in the menu** needs a scene built anew, `at_level`, and `prepare`. It changes shaders, so do it behind
  a short pause, not in the middle of play.
- **30 frames a second** is `level_for(..., 33.3)` and `budget.pace(33.3)`.

## What each level keeps

Rain, snow, wet ground, puddles, marks, fog and the number of lamps are the same at every level.

| | `low` | `medium` | `high` | `ultra` |
|---|---|---|---|---|
| Meant for | an M1 at 30 frames a second (estimate) | a GTX 1660 at 1080p and 60 (estimate) | an RTX 3070 at 1440p and 60 | room to spare |
| Picture drawn smaller by | 1.5 | 1 | 1 | 1 |
| Shadows reach, of what you set | half | three quarters | all | all |
| Lamps that cast shadows, at most | 0 | 1 | 2 | 4 |
| Occlusion | none | half | full | full |
| Bloom, light probes | no | yes | yes | yes |
| Contact shadows, smoothing | no | no | yes | yes |
| Puddles and shiny things mirror | the surroundings | the frame | the frame | the frame |
| Live surroundings | drawn once | drawn once | 30 units | all |
| Clouds | flat | flat | with volume | with volume |
| Grass a square unit; reach, at most | 600; 50 | 900; 70 | as set; 100 | as set |
| Relief | none | to half its distance | all | all |
| Fine relief, soft hair | no | no | yes | yes |
| Detail | 0.7 | 0.85 | 1 | 1.3 |

A level is a plain value. To keep one thing, change it: `mut level := gfx3d.medium()`, then `level.smoothing = true`.

## What a frame costs

One village street in the rain: grass, four lamps, people, puddles, probes, clouds. In milliseconds, the longer of the
card's time and the program's, and on the M2 the time a frame takes in a window; 16.7 is 60 frames a second. Measured
2026-12-28 with `tools/job3d/levels.sh`, the RTX 3070 at 1080p on 2026-12-26.

| | `low` | `medium` | `high` | `ultra` |
|---|---|---|---|---|
| RTX 3070, 2560x1440 | 2.4 | 5.3 | 7.7 | 8.1 |
| RTX 3070, 1920x1080 | 1.7 | 3.4 | 5.4 | 5.6 |
| M2, 1920x1080 | 5.2 | 15.0 | 23.0 | 23.6 |
| Card memory, RTX 3070, 2560x1440 | 390 MB | 419 MB | 528 MB | 528 MB |

The steps between them, drawn smaller each way:

| | `medium` 1.5 | `medium` 1.25 | `high` 1.25 |
|---|---|---|---|
| RTX 3070, 2560x1440 | 3.6 | 4.4 | 6.3 |
| M2, 1920x1080 | 9.6 | 11.8 | 17.8 |

`level_for` took half a second on the RTX 3070 and chose `ultra`. On the M2 it took 1.4 seconds and chose `medium` drawn
1.5 times smaller for 60 frames a second, and `high` at full size for 30. A level far too slow is dropped after a few
frames.

## What each effect costs

What the street at `ultra` takes less without it, in milliseconds of a frame: the RTX 3070 at 2560x1440, the M2 at
1920x1080 as time in a window. Differences under 0.05 are noise, on the M2 under 0.3. The prices do not add up exactly,
since effects share work.

| Effect | RTX 3070, card | RTX 3070, program | M2 | Without it |
|---|---|---|---|---|
| Shadows, all | 1.7 | 1.9 | 2.8 | Nothing stands on the ground |
| ... of four lamps | 0.6 | 0.4 | 0.9 | Lamps shine through walls |
| Grass | 0.8 | 0.1 | 5.4 | |
| Clouds with volume | 0.7 | 0 | 3.3 | Flat painted clouds |
| Live surroundings | 0.6 | 1.7 | 0.5 | Windows mirror a still picture |
| Occlusion | 0.6 | 0.1 | 2.5 | Things float over the ground |
| Bloom | 0.5 | 0.1 | 0.3 | Lamps do not glow |
| Light probes | 0.5 | 0 | 3.2 | Rooms are flat |
| Skin, cloth and hair | 0.45 | 0.1 | 0.8 | Skin like plastic |
| Rain, puddles and cover | 0.4 | 0.1 | 2.5 | |
| Relief | 0.3 | 0 | 1.5 | Stones look flat close by |
| Mirrored frame | 0.3 | 0 | 1.5 | Wet streets mirror the surroundings only |
| Contact shadows | 0.3 | 0 | 0.6 | No small shadows under stones |
| Smoothing | 0.2 | 0.1 | 0.8 | Fine edges crawl |
| Marks | 0.2 | 0.1 | 1.0 | |

To measure your own scene, read `renderer.timings()`: `gpu_ms` over `cpu_ms` means that the card is what is slow, and a
smaller picture or fewer effects help. The other way round, draw fewer things.

## When frames run late

The budget judges every half second and turns one thing at a time: first detail above what the scene asks for, then the
size, one factor at a time, then the detail down to half. What does not help is given back. The way up is slower: a
larger picture is tried after ten seconds with room, and one that does not hold is not tried again for 30 seconds, then
60, up to 300. The level stays as it is; `budget.at_least()` tells you when to offer another.
