# 1467. A stateful greedy decode session on `std.neural`: on-device pick, truncate, an asynchronous feed, an engine query (std.neural.21 to std.neural.26)

- **Status:** Accepted (experimental in 0.3)
- **Date:** 2026-12-02
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); the designer asked for the Neural Engine primitives
  ail-llm needs, with ail-llm deciding how to use them (2026-12-01); no syntax is added
- **Topic:** 13 — GPU and accelerators
- **Spec rules:** [std.neural.21 to std.neural.26](../spec/std-neural.md)
- **Relates to:** [ADR 1451](1451-std-neural-core-ml.md), kksimp/ail#2083, kksimp/ail#1956

## Context

ail-llm's helper drafter is a 0.5B decoder (24 layers, width 896, 4-bit weights) that must run on a unit the main model does not
use, an NPU first. `std.neural` (ADR 1451) can write and run a model and keep states, but a program had to build the decode
loop by hand: read 151,936 logits back to find the argmax, copy a cache, handle a refused draft, and block a whole thread
for a prediction. The issue asks for a session over such a model.

## Decision

- **The end of the model, on the device.** `Program.pick_head(logits, axis, second)` writes `top` (`argmax`), `logprob`
  (`-ln(sum(exp(x - max)))`, the sum scaled by 1/1024 against half precision's 65,504) and, with `second`, `second` and
  `margin` (the largest minus the next, found by pushing the tied largest elements down by 60,000). New op `Program.log`.
  Only four numbers per token leave the engine.
- **`Session` over a loaded model**, by a naming convention that `pick_head` completes: inputs `ids` (`I32`, `width`
  elements) and `pos` (`I32`, the position of the first), outputs `top` and `logprob` per id, attention up to the token's
  own position. The cache is the model's states (macOS 15), so a token ships only the ids and the position.
- **`feed(ids) Pick`** runs `width` tokens at a time (the last run padded; the padding sits past the new position and is
  overwritten), so one call can prefill a prompt. **`truncate(n)`** is `pos = n`: nothing is copied because the model never
  reads past the position. `reset()` zeroes the states.
- **Asynchronous use** without a new primitive: `submit(ids)` spawns a task that runs the prediction (Core ML calls block
  only that task's thread) and sends a reply on a channel; `Job.result()` receives it, which parks only the waiting
  task. The session holds the tasks in a `TaskGroup` (task handles cannot be stored) and an `Atomic[bool]` marking a job in
  flight, so a second call before the first ends is refused, not raced. The method is `result` and not the asked-for
  `wait`: the native compiler reads every `.wait()?` as a task's wait.
- **Capability.** `neural.engine()`: macOS on Apple silicon, the only macOS AIL supports (ADR 0004). Where the ops landed:
  `Model.engine_gain(runs)` times the model against a CPU-only copy of itself (a ratio of about 1.3 or more means the
  Neural Engine or GPU ran it). `MLComputePlan` stays out (ADR 1451: its completion block would run on a thread AIL did not
  start, `ffi.cb.4`).
- **Compile cache.** `compile_cached(package, cache)` keeps the compiled model under `cache` named by a hash of the
  package's model file plus the weight file's size and date; `load_cached` loads through it. `load` of a package still
  compiles into a fresh temporary directory each time.

## What is not here, and why

- **`neural.load(dir)` from ail-llm's weight files.** Which layers run on the Neural Engine, how weights are packed and how
  the model is built from a checkpoint are ail-llm's decisions (the designer, 2026-12-01); it drives `Program`. A loader
  that knows ail-llm's file format would put that format into `std`.
- **A key/value cache in input buffers.** ADR 1451 measured it 20% faster than states at 1024 positions (18.3 against 22.4
  ms for a 1.5B model), since `slice_update` and `write_state` run on the CPU. Its layout is the model's business; ail-llm can
  keep using `Model.run` and `Feature.copy_part` for it. `Session` takes the state form the issue asks for; a model
  with no states works too (the cache is then whatever its inputs hold).
- **Numbers on the M2** (ms a token at 64, 256 and 1024 positions, load and compile time, peak memory, the slowdown of a CPU
  or GPU loop beside it) are not in this change: they need a 0.5B-shaped model built with `Program` and a quiet Mac. The
  checked part is the convention and the arithmetic on a small model (`tests/cases/std_neural_session.ail`, run by
  `tools/neural/mac-session-job.sh`); the 0.5B bench is the next step, and ail-llm's own decode can time the session
  directly once it builds the model.

## Rejected alternatives

- **`feed` returning a tuple `(id, logprob)`.** A struct names the four fields and takes the optional `second` and `margin`.
- **A session type that owns a thread.** The task and channel already give "park only the waiting task".
- **`Session.submit` returning a handle of the spawned task.** A task handle cannot be stored or returned.
- **Greedy sampling with a temperature, top-k or a seed.** Only the greedy pick was asked for and the main model verifies
  every token.
