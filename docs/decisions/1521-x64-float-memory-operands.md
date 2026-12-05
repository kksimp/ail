# 1521. x86-64 float operations read constants and spilled operands from memory

- **Status:** Accepted
- **Date:** 2026-12-05
- **Decided by:** AI (delegated, [ADR 0076](0076-delegated-decisions.md)); float speed lane (Kaleb 2026-12-05:
  float benchmarks toward 0.85x C); not syntax
- **Topic:** native backend
- **Spec rules:** [native.memop.1](../spec/23-native.md)

## Context

Float constants are rebuilt at each use (`is_remat`), and the x86-64 code generator rebuilt one as a `vmovsd` from
the constant pool into a scratch register, followed by the operation. A spilled operand was loaded the same way.
In raytrace these constant loads were 7% of all instructions executed (8.3M of 119M); `x > 0.001`,
`c * 255.0` and `x + 100.0` each paid a load before the operation. AVX's `vaddsd`, `vsubsd`, `vmulsd`, `vdivsd` and
`vucomisd` take their last operand from memory in the same instruction.

## Decision

In `compiler/x64/gen.ail`, a `float` `+ - * /` or comparison whose second operand is a pool constant or sits in a
spill slot uses the memory form of the instruction. `+` and `*` swap a non-NaN constant first operand into second
place: IEEE addition and multiplication are commutative, and with only one possible NaN operand the propagated NaN
is the same. A `+0.0` that must be in a register (`0.0 > x` is compiled as `ucomisd 0.0, x`) is made with
`vxorpd r, r, r` instead of a load. ARM64 has no memory-operand floating-point arithmetic and is unchanged; ADR 0008
asks for the best code on each target, not the same instructions.

Measured (cloud x86-64, callgrind, perfbench): raytrace -4.6% instructions (152.65M -> 145.57M) on main; the other twelve programs
change only by alignment padding (nbody +0.18%, all of it `nop`). Outputs byte-identical.

## Rejected alternatives

- **Keeping loop-invariant float constants in registers.** It removes the load entirely inside loops, but needs the
  allocator to hold a rebuilt value, and costs a register where pressure is high (nbody spills already). The memory
  operand is free of that trade.
- **Folding a constant first operand of `-` or `/`, or the first operand of `<`.** Not expressible: the memory
  operand must be the last one, and swapping `<` into `>` reverses which way an unordered (NaN) comparison falls.
- **`vxorpd` for every `+0.0` operand.** As the second operand the memory form is one instruction; the `xor` and a
  register form would be two.
