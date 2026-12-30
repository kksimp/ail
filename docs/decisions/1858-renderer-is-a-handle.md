# 1858: A std.gfx3d Renderer is a handle to one state

- Status: Accepted
- Date: 2026-12-26
- Decided by: AI (delegated, ADR 0076)

## Context

`render.Renderer` was a plain struct that holds device handles and what it knows about them (targets and their
size, pipelines made on first use, meshes on their way). A copy had its own knowledge of the same device. When one
copy remade a target, the other still held the handle that was destroyed: two copies used in turn, in one task,
crashed, and so did a renderer handed to two tasks. The checker accepts both.

## Decision

The state is a private struct in a `Mutex`, and a `Renderer` holds only that. Each public method takes the lock for
the call and runs the private method in place (std.gfx3d.144). No program changes.

## Rejected

- A `unique` renderer: a program that copies or stores one would no longer compile.
- Copies that keep their own state and a shared counter: a copy that is behind fails at run time.
- A lock alone, with the state still copied: one task with two copies has no race and still crashes.

## Consequences

A call costs about 70 ns more (Linux x86-64). Calls from several tasks take turns, a whole frame at a time. A method
called on the private struct while the device is taken out of it can still make the compiler copy the state; the
test `gfx3d_frame_copies` counts collections over 100 frames of 4,000 items and fails when it does.
