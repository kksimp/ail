# 1471. `std.sched`: compute units and a learned row split between them

- **Status:** Accepted
- **Date:** 2026-12-03
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer approved the CPU and GPU prompt split (2026-12-03) and asked for non-syntax calls to be made (2026-11-30).
- **Topic:** 17 — Standard library, 11 — Concurrency
- **Spec rules:** [std.sched.1 to std.sched.8](../spec/std-sched.md)

## Context

[#2065](https://github.com/kksimp/ail/issues/2065): GPU, CPU core classes and the Neural Engine should act as one pool,
with work placed at run time on the units that are free. The first use is a prompt product whose rows the GPU and the
CPU's performance cores share at the same time on unified memory (kksimp/Ail-LLM#99; FusionML measured 1.15 to 1.38x
on M-series prefill). The best shares change with the machine and with load, and on a shared bus one unit's traffic
slows the other (M2: CPU -40%, GPU -17% beside each other), so shares timed on each unit alone are wrong. The designer
added: never slower than the best fixed placement on a quiet machine, so no periodic probing.

## Decision

- A library module in pure AIL, `std/sched/sched.ail`; registration lines only, no syntax, no runtime code.
- `sched.units()` lists the CPU classes from `conc.par.28` (`cpu.fast`, `cpu.slow` when there is a spare pool). A
  device is declared by the program (`sched.unit`), so the module does not open a GPU and does not depend on
  `std.gpu`.
- `Split`: the program declares the shares it would hard-code; `plan(n, align)` gives rows a unit, `done(rows, ns)`
  records each unit's own time. The split learns from work done (a quarter step a job), so a quiet machine pays two
  clock reads a unit and runs the declared placement from the first job.
- Bus-aware by measurement: costs are kept per unit beside the others and alone. The split's cost is
  `1 / sum(rates beside)`; it moves to one unit alone when that is predicted faster by the margin (5%), so a split
  that loses bandwidth to itself is dropped with no bus model and no per-device constant.
- Probes only on a signal (a placement never measured, or the one in use drifting by a quarter), each a real job, and
  only while the time probes lost stays under 0.5% of the site's time; `tune` sets both, 0 never probes.
- The split holds no handles and runs nothing: the program starts each unit's rows (GPU command buffers, a `par for`
  on the CPU) and waits for them. The GPU's own time comes from the command buffer (`Device.prepared_ns`, GPU lane).

## Rejected alternatives

- **Wait handles across CPU tasks, GPU command buffers and Neural Engine jobs (#2065 item 2) in this change:** needs
  runtime parking on a device completion and handles that can go in a list (conc.task.5 forbids that today). The split
  needs neither, so it ships first; waits follow as their own ADR.
- **`sched.site(name, forms)` timing each form beside each other form (#2065 item 3):** for a row split the forms are
  one function on different rows, and costs beside each other are what a split measures anyway. Kept for job kinds
  that differ (drafts, verify passes) once ail-llm uses them.
- **A bus model from declared bytes a run (#2065 item 4):** measured costs beside each other already include the
  bus; a model adds constants per machine. Declared bytes can come back if two different sites share a bus.
- **Placement cached on disk per machine:** first runs already use the declared shares; a cache needs a file the
  program did not ask for. Revisit if first-run learning shows in ail-llm's times.
- **Timing the split itself (spawn each unit's part):** a task blocked in a GPU wait holds a pool worker that the CPU
  rows need; the program knows each unit's finish time better.
