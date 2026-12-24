# 1709. Shaders for std.gfx3d are ordinary AIL functions

- **Status:** Accepted
- **Date:** 2026-12-23
- **Decided by:** AI (delegated, ADR 0076); the designer can still choose the `shader fn` marker
- **Topic:** graphics
- **Spec rules:** std.gfx3d.41 ([std-gfx3d.md](../spec/std-gfx3d.md))
- **Extends:** [ADR 1692](1692-std-gfx3d.md)

## Context

Programs need their own rules for a surface's color (water, lava, team colors, a dissolve). AIL has no syntax for GPU
code, and new syntax needs the designer's approval. The CPU rasteriser must draw the same picture as the GPUs.

## Decision

A shader is a function `fn(s gfx3d.Surface) gfx3d.Color`, given by name to `gfx3d.shader`. The compiler turns its body
into a straight list of scalar operations (`compiler/shader`), which std.gfx3d turns into a Metal function and into
SPIR-V inside its own fragment shader; the CPU rasteriser calls the function itself. Calls are inlined, structs are
split into their parts, both branches of an `if` are computed and one picked, and a `for` over constant ends is unrolled.
A shader has no side effects, so picking is exact. What the list cannot hold is a compile error at its line.

Surfaces only: the function replaces the surface's color before lighting, shadows, tone mapping and fog. Vertex
shaders (wind, waves) can follow with the same translation.

## Alternatives

- **A `shader fn` marker.** Checks the function where it is written; a new keyword. Can be added later without breaking
  programs.
- **Metal source in a string**, translated by `std.gpu.msl`. A second language, mistakes only when the program runs, and
  no CPU picture.
- **An interpreter of the operations in the fragment shader.** One pipeline for every shader, but slow on every pixel.
- **The compiler writing SPIR-V and MSL itself.** Ties the compiler to std.gfx3d's shader layout; with a list, the
  renderers keep that to themselves and the list is testable without a GPU.

## Consequences

- Only the native build makes shader code; `ail check` does not report what a shader can't do, `ail build` and `ail run` do.
- No `while`, `break`, `int` that depends on the surface, `%`, texture reads, lists or strings yet. At most 4096
  operations and 64 turns of a `for`.
- A shader reads the scene's `time` and four `params`; per-item values would need a wider instance record.
