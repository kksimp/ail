# 1916. Half sums for cooperative matrices, and shifts for constant divisors on CUDA

- **Status:** Accepted
- **Date:** 2027-01-01
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** std.gpu
- **Spec rules:** std.gpu.72, std.gpu.73, std.gpu.61 ([std-gpu](../spec/std-gpu.md))

## Context

Prompts of language models on an NVIDIA card are products of half matrices on the tensor cores. The translated kernels
could only sum them in `float`, and the PTX that `std.gpu.ptx` wrote had three costs of its own, found by reading the
machine code `ptxas` makes for a compute capability 8.6 card:

- an integer `/ 8` or `% 8` was a whole division by reciprocal, about twenty instructions, also when the divisor was a literal;
- half vectors were computed one element at a time;
- a half constant inside a vector was written as an `f32` literal, which `ptxas` refuses.

## Decision

- A half accumulator type, `coop_half16x16_acc`, and `coop_add(d, h)` to add it to a `float` one. `Device.coop_half_sums()`
  says where it runs: CUDA with `coop_matrix()`, and NVIDIA's Vulkan driver.
- `std.gpu.ptx` makes a division or remainder by a constant power of two from shifts, rounding to zero as before.
- `std.gpu.ptx` makes `+`, `-`, `*` and `fma` of half vectors `f16x2` instructions. Both forms round once an element and
  keep subnormal numbers, so the results are the same.
- A signed remainder `a % b` is translated as `a - a / b * b`, in `std.gpu.msl` and in the kernels of `--accel`. Vulkan leaves
  `OpSRem` of a negative number undefined, and NVIDIA's driver makes a bit mask of it for a power of two (-1 % 8 gave 7).
- A SIMD-group reduction of a vector shuffles all components side by side on CUDA, where one component after another waited
  for each of its five shuffles.
- `Device.make_ready` (std.gpu.73) has Vulkan's driver compile pipelines ahead and several at once. On an RTX 3070 the first
  prompt of a language model spent 0.8 s and its first token 0.25 s in compilations made one by one at the first run.

Machine instructions of three kernels of a language model runner (`ptxas -O3`, compute capability 8.6), before and after
the shifts: a prompt's product 2,760 and 1,672, a prompt's attention 1,584 and 1,000, a one-token product 1,384 and 1,088.

## Rejected alternatives

- **Half sums chosen by the translator.** A half sum is less exact and overflows at 65504, so the kernel has to say where it
  is enough and how many steps it takes before the sum goes to `float`.
- **`coop_float16x16_acc(h)` as a conversion.** It would hold a second `float` matrix in registers for one addition.
- **Leaving the divisor to `ptxas` as a literal.** Tried: it still divides by reciprocal.
- **Multiply-and-shift for other constant divisors.** No kernel divides by one in a loop so far.
