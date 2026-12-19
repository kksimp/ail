# 1652. Native stack frames start zeroed

- **Status:** Accepted
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 06 — Memory; native code generation
- **Spec rules:** `mem.gc.12`; amends `mem.gc.2` ([06-memory.md](../spec/06-memory.md))

## Context

The collector scans every thread's stack conservatively (`mem.gc.2`, ADR 0563). The x64 and
ARM64 prologues moved the stack pointer down and left the new frame as the stack had it: a
spill slot or padding word the function had not yet written still held whatever an earlier
call at that depth stored there. When that word was a pointer to a container that had become
garbage, the collector marked the container and everything it held.

ail-llm showed how much this costs. In a 256-token prompt pass of a hybrid model (Qwen3.5
0.8B, gated delta net and attention layers), a census of the marked blocks at each layer
found the per-token lists of the last attention layer (2,048, 1,024 and 512 numbers a token,
five containers' worth) still marked through every later layer, about 45 MB of a 200 MB live
set: the next layers' frames at that depth never wrote the slots that pointed at them. The
heap goal follows the live bytes (`mem.gc.5`), so the peak heap carried them twice over. A
deep recursive call at the top of each layer that overwrote the stack below took the live set
at the start of a layer from 98-114 MB to 55-69 MB.

## Decision

1. The prologue zeroes the whole frame it allocates, slots, saved-register space and
   alignment padding, after moving the stack pointer and before saving registers: one
   `mov qword [rsp+k], 0` a word on x64, `stp xzr, xzr` a pair on ARM64 (`str xzr` pairs past
   the 504-byte reach of `stp`). The stores run from the top of the frame down, the order the
   stack grows in, so a Windows guard page is touched before the pages below it.
2. `AIL_OPT_OFF=framezero` at build time turns it off, for measurement.

Measured on a 4-core x86-64 cloud box, ail-llm on Ail-LLM main e41890d, `--act 8`, 428-token
prompt and 64 tokens, 4 threads, best and worst of 4 interleaved runs:

| | peak RSS MiB | prompt tok/s | decode tok/s |
|---|---|---|---|
| Qwen3.5 0.8B Q8_0, frames as they were | 1182-1191 | 180-195 | 29.8-33.2 |
| Qwen3.5 0.8B Q8_0, frames zeroed | 1127-1131 | 190-202 | 30.7-32.5 |

The generated text is the same (zeroing cannot change a number). Dense models whose heap stays
under the goal's floor keep their peak RSS; their speed is level. The code grows by the stores:
about 3% on a small program.

## Rejected alternatives

- **Precise stack maps.** The collector would know which slots hold pointers at each call, and
  a dead slot in a running frame would stop counting too. That is a new contract between the
  register allocator and the collector at every call and stop point; zeroing removes the
  larger part of the problem (slots of frames that are new) with a change to the prologue.
- **Zeroing only the slots that may hold a pointer.** The allocator shares slots between values
  of different types, and padding words are never typed; the frames are small, so the stores
  saved would be few.
- **A `std.gc` call that wipes the stack below the caller.** It would make every program that
  wants its garbage collected place calls by hand, at the depth that matters, and it does
  nothing for frames above the call.
- **`rep stosq` / a loop.** It needs `rdi`, `rcx` and `rax`, which hold arguments at the
  prologue on x64; straight stores keep the argument registers untouched.
