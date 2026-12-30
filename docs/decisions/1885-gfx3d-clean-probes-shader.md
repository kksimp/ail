# ADR 1885: a second mesh shader for probes with nothing between them

- Status: Accepted
- Date: 2026-12-28
- Decided by: AI (delegated, ADR 0076)
- Spec: std.gfx3d.153

## Context

A cell of light probes is clean when its eight probes see one another: a card
blends them with three reads of a picture. Other cells weigh the eight probes
one by one in a loop (ADR 1806). On an Apple M2 at 1920x1080, `levels.ail` at
high (2026-12-28, three turns each, frame time):

| mesh shader | frame | light probes' share |
|---|---|---|
| as before | 23.07 ms | 3.21 ms |
| every cell marked clean, loop in the shader | 22.18 ms | 2.30 ms |
| the loop not in the shader | 20.29 ms | 0.44 ms |
| the same, picture in 8 bits a channel | 20.22 ms | 0.41 ms |
| the same, no picture reads | 19.99 ms | 0.16 ms |

The loop costs 1.9 ms by being in the shader, when no pixel runs it. The
reason is a guess (the registers it holds).

## Decision

On Metal only. The effect bit `gfx3d.EXTRA_WALLS` says that probes need the
loop. A renderer adds it for probes where `walled()` is true, so the pipelines
with and without the loop are two sets like those of any other effect: a set
with the loop can stand in for one without. Only `prepare` of a scene whose
probes need no loop makes the set without it, with the set that has it, so a
change of the probes in play makes no pipeline. The set with every effect holds
the loop.

## Cost

A scene that is clean when it is prepared makes its mesh pipelines twice. On
the M2, making both for `levels.ail` high took 6.0 s where one set took 4.0 s,
the first time; later starts took 1.3 s either way, Metal having kept the
compiled shaders. A scene with walls, or one drawn without `prepare`, makes one
set as before, and keeps the loop even if its walls come down later.

Vulkan keeps one shader. Built the same way there, an RTX 3070 drew each frame
in the same time (probes 0.54 ms either way) and took 4.7 s where it took 3.3 s
to make `levels.ail` high ready.

## Rejected alternatives

- Both sets for every scene with probes: a scene with walls would pay the
  second one for a change that may never come.
- Making the second set after the first picture: needs a task that outlives
  the call that starts it.
- A choice for each box: a scene with one box gains nothing.
- A choice for each item: the large surfaces, most of the pixels, touch cells
  near walls; only small items would move, and draws would have to be split.
- A picture in 8 bits a channel: no faster, and light bands.
- Marking every cell clean: light passes through walls.
