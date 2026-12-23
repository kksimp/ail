# ADR 1744: a sky worked out from the air, as pictures

- Status: Accepted
- Date: 2026-12-23
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.72

## Context

A scene's surroundings are six pictures (std.gfx3d.50). They are drawn as the
sky (std.gfx3d.56), mirrored, and light the scene (sky light, bounce). Until
now a program had to paint them itself, and a hand-painted gradient is the
first thing that gives a scene away: the wrong blue, no glow around the sun,
a sun and a sky that do not agree at dusk, no clouds.

## Decision

`gfx3d.sky_faces(Sky, size)` builds the six pictures from the sun's
direction, the haze and the cloud cover: sunlight scattered once by air and
haze over a round ground, twelve steps a sight line and six towards the sun,
and one flat layer of noise clouds lit by the sun and the sky overhead.
`sky_light`, `sky_sun` and `sky_cloud` are public so a program can match its
sun's colour and fog to the sky. It is a builder: the renderers are not
changed, there is no shader code, and a scene that does not call it pays
nothing. At 128 a side it takes about a quarter of a second on one core.

Light scattered more than once is not followed. Without it the horizon at
noon comes out brown, because the long sight line loses its blue and nothing
fills it back in. The air on the way to the eye therefore counts at 0.4 of
its thickness, a fixed stand-in chosen by eye against photographs of clear
noon and dusk skies.

## Rejected alternatives

- **The sky worked out in the fragment shader every frame.** It follows the
  sun at no build cost, but it is three shaders to keep alike, costs every
  frame at 1080p for a picture that rarely changes, and mirrors, sky light
  and bounce would still need the cube. A program that moves the sun can
  rebuild a small cube every few seconds, or one side a frame.
- **Tables of scattering looked up at run time** (the usual way in large
  engines). Exact with many orders of scattering, but far more code than a
  builder needs; the cube is already the table.
- **Clouds as lit volumes marched in the frame.** The right answer for
  flying through them, and dear: several milliseconds at 1080p even at
  quarter size. A layer in the pictures costs nothing a frame; moving
  clouds wait for a need.
- **Reading the sky from picture files.** Nothing to decide: `environment`
  already takes any six pictures.

## Consequences

The pictures hold screen values, so the sun's disc is no brighter than
white; the sun itself still lights the scene through `Light`. Clouds do not
move and do not shade the ground.
