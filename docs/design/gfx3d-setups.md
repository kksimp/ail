# Which std.gfx3d effects to turn on for a 60 fps game

Non-normative. Three setups, each with what it adds to a frame at 1920x1080 on an Apple M2 (Metal) and an RTX 3070
(Vulkan). A frame at 60 fps has 16.7 ms; the costs below are GPU time over the same scene with the effects off,
measured 2026-12-23 with `tools/job3d/showcase.ail` (a street at dusk, 164 items, three lamps). That scene with
everything off takes 2.0 to 2.5 ms on the M2 and 1.3 to 1.5 ms on the RTX 3070. A setup's cost is the sum of its
lines, each measured alone, so it is an estimate; the rows marked *measured whole* are one run.

What a scene's size costs (items, triangles, pictures) is separate: see `tools/job3d/world.ail`. Passes over the
frame (ambient occlusion, bloom, smoothing, grading) cost by the picture's size and not by the scene, so they cost
the same in a large world.

| Setup | M2 | RTX 3070 | For |
|---|---|---|---|
| Light | about +0.5 ms | about +0.1 ms | any machine; a large world on an M2 |
| Balanced | about +3.8 ms | about +0.7 ms | the default for a game on an M2 |
| Best | about +10.8 ms | about +1.9 ms | a discrete GPU; on an M2 only a small scene |

## Light

Shading that costs almost nothing, because the lamps' shader works it out in the pass that draws the scene.

| Turned on | M2 | RTX 3070 |
|---|---|---|
| `Light.shadows` with `shadow_reach` and `shadow_steps: 3` | +0.01 | +0.03 |
| Sky light, `Light.ground_color` | 0.00 | 0.00 |
| Fog and a `Grade` (tone mapping) | in the base scene | in the base scene |
| Normal and roughness maps | +0.12 | +0.01 |
| Light through leaves, `Instance.through` | +0.06 | 0.00 to +0.05 |
| The sky mirrored, `Light.mirror`, and `Scene.wetness` | +0.01 | 0.00 |
| Surroundings, `Scene.environment` | +0.04 | 0.00 to +0.01 |
| The sky drawn, `Scene.sky` | +0.25 | +0.05 |

## Balanced

Light, and the passes over the frame at their cheaper settings.

| Turned on | M2 | RTX 3070 |
|---|---|---|
| Ambient occlusion with the contact shade at half size, `Occlusion(contact: 1.5, half: true)` | +1.75 | +0.23 |
| Bloom | +1.23 | +0.26 to +0.29 |
| Colour grading, `Scene.look` | +0.28 | +0.04 |
| Eye adapting, `Grade.adapt` | waits for a run | 0.00 |

## Best

Balanced, with occlusion at full size and everything else.

| Turned on | M2 | RTX 3070 |
|---|---|---|
| Ambient occlusion with the contact shade at full size, in place of half | +3.28 | +0.51 |
| Shadows from the two nearest lamps, `Light.lamp_shadows: 2` | +0.21 | +0.25 |
| Halos around the lamps, `PointLight.halo` | +0.43 | waits for a run |
| Bounced light, `Light.bounce` | +0.12 | waits for a run |
| The scene mirrored, `Scene.reflections` | +0.02 over the sky drawn | waits for a run |
| Shafts of light, `Light.shafts` | waits for a run | waits for a run |
| Smoothing over frames, `Scene.smoothing` | +1.55 | +0.18 |
| Everything but smoothing and grading, *measured whole* | +8.99 | +1.62 |

On the M2, Best leaves about 3 ms of the 16.7 for the scene itself once the base scene's 2.5 ms are counted, so it
fits a small scene only. Dropping full-size occlusion for half size gives back 1.5 ms, and smoothing another 1.55.

## Choosing

```ail
use std.gfx3d

## The passes of the Balanced setup, for a scene that already has its lights.
fn balanced(mut scene gfx3d.Scene)
    scene.occlusion = gfx3d.Occlusion(radius: 0.6, contact: 1.5, half: true)
    scene.bloom = gfx3d.Bloom(threshold: 0.75, strength: 0.6)
    scene.look = gfx3d.Look(saturation: 1.1, contrast: 1.05)

fn main()
    mut scene := gfx3d.scene(gfx3d.camera(gfx3d.v3(0.0, 2.0, 8.0), gfx3d.v3(0.0, 0.0, 0.0), 50.0, 1.78), [], 0x2a3550)
    balanced(mut scene)
    print(scene.bloom != none)
```

- Every effect is off by default, and one that is off costs nothing.
- A game can measure itself: `Timings.gpu_ms` (std.gfx3d.29) while frames are drawn back to back; see
  [gfx3d-lighting-costs.md](gfx3d-lighting-costs.md) for why a card's idle clock misleads.
- Halos, shafts and bloom all add light. Together and strong they wash a bright scene out; halos and shafts suit
  night and mist, where the rest of the frame is dark.

## Still to measure

The M2 numbers for eye adapting and shafts, the RTX 3070 numbers for halos, bounced light, the mirrored scene and
shafts, and both machines again at the head that joins this work (PR 3313). Integrated GPUs on Windows and Linux are
not measured at all.
