# ADR 1769: `mem.copy` writes a `List[u8]` to a pointer in one copy

- Status: Accepted
- Date: 2026-12-24
- Decided by: AI (delegated, ADR 0076)
- Spec: std.mem.2

## Context

A program that builds bytes for C, a GPU buffer or a mapped file builds them
in a `List[u8]` (`push_f32_le` and the like). To hand them over it needs
their address, and the only road to one was `bytes.from_list(xs)`: a new
value and a copy of every byte, before the copy to where they were going.
`std.gfx3d` does that with every frame's item records on both GPUs: 3.2 MB
for 20,000 items, copied twice. Measured on x86-64 Linux, the two copies
take 0.51 ms and one takes 0.23 ms, and the first leaves 3.2 MB for the
collector each frame.

An `extern c fn` cannot take a `List[u8]` (`ffi.decl.3`), and a list's
address is not a value a program can hold: the list may grow and move its
bytes.

## Decision

`mem.copy(dst *u8, src List[u8])`, an unsafe operation of `std.mem`: the
runtime copies `src.len()` bytes from where the list keeps them to `dst`.

- **Exactly the list's length.** There is no count argument. A part of a
  list is a slice of it.
- **The destination's size is the caller's promise**, as for every write
  through a pointer. A block of `std.mem` is still checked, as `p.write` is:
  a copy past its end or into a freed block traps and copies nothing
  (`unsafe.ptr.5-6`). Memory from elsewhere (a GPU buffer's contents) cannot
  be checked.
- **An empty list copies nothing and looks at no pointer**, so a caller
  need not guard a frame with nothing to draw, whose buffer may not exist.
  Any other copy to a null pointer traps (`unsafe.ptr.4`).
- **The list stays put.** The collector does not move objects (ADR 0563),
  and the list is the caller's own argument for the whole call, so the
  conservative scan keeps its bytes in every collector mode, low-pause
  included. The address never leaves the runtime's function.

## Rejected alternatives

- **`xs.addr()` or a pointer to the list's bytes.** The address dies at the
  next `push`; a program that kept it would write through a dangling
  pointer with no rule to stop it.
- **Let `extern c fn` take a `List[u8]` as a pointer.** The same dangling
  address, in the hands of C code that may keep it, and a hole in
  `ffi.decl.3`.
- **A count argument, `mem.copy(dst, src, n)`.** One more number to get
  wrong; `xs[a..b]` says it already.
- **Make `bytes.from_list` free by taking over the list's bytes.** The list
  is still the caller's and may be reused for the next frame, which is what
  the renderers do.
- **Trap on an empty list with a null pointer.** It would make every caller
  write the guard, for a call that touches no memory.

## Consequences

`std.gfx3d`'s Metal and Vulkan renderers copy a frame's records, joints and
particles once. Other places in std with the same pattern (a `List[u8]`
made into `bytes` only to be copied to an address) can change over one at a
time. The name `copy` is taken in `std.mem`; a copy between two pointers,
should one be wanted, is C's `memmove`.
