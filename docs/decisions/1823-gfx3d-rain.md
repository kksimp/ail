# ADR 1823: rain falling in the air is a scene setting

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.116
- Amends: [ADR 1692](1692-std-gfx3d.md)

## Context

std.gfx3d had wet ground, rings and a roof cover (ADRs 1782 and 1794) and no
rain in the air (issue 3506). A game drew its own: one mesh of 4,400 strips,
drawn twice. It could not be hidden under roofs, and it cost the vertices of
both draws whatever the strength.

## Decision

- **`Scene.rain`, 0 to 1,** and no items, meshes or particles. The streaks are
  made in the vertex shader from their number, the clock and the wind, so a
  frame uploads one block of 96 numbers.
- **Thin and faint, out to 40 units:** 20,000 streaks at 1, 1.2 pixels wide at
  any distance, weaker far off. Wide strips near the eye read as scratches on
  the lens, and a short reach leaves far trees and houses dry.
- **Spread by distance, not by volume:** each drop wraps in a box of its own
  width. One wide box would put almost every drop far away.
- **`Scene.rain_lean`, 0.25:** the share of the wind the drops take, so they
  fall nearly upright while plants bend.
- **The roof cover is one texel of the map,** not the soft edge surfaces use: a
  thin streak does not show one, and it is read for every drop.
- **No haze and no wetness come with it.** A game sets `Scene.fog` and
  `Scene.wetness` itself; a haze that goes with full rain is near
  `Fog(density: 0.01)`.
- A strip of four points a streak, one draw, no vertex buffer.

## Rejected

- **Particles (std.gfx3d.40):** 20,000 records made and uploaded every frame,
  each a camera-facing rectangle that cannot lean or end at a roof.
- **Two layers of 4,400 wider strips:** what was tried first; near strips were
  broad and white and nothing fell past 18 units.
- **Lines of one pixel:** their width and coverage differ between devices;
  a strip of a known width is the same everywhere.
- **Fog added by the rain:** it would change a game's own haze.

## Not yet

Splashes where drops land, placed by `rain_cover`, and snow.
