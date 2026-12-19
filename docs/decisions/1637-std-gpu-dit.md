# 1637. `std.gpu.dit`: diffusion transformer pieces on the GPU

- **Status:** Accepted (experimental; number provisional until the integrator assigns one)
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library; GPU
- **Spec rules:** `std.gpu.66` ([std-gpu.md](../spec/std-gpu.md))

## Context

ail-llm's image model runs its transformer on the GPU with std.gpu's batched product and flash attention, but the
rest of a diffusion transformer block (adaptive layer norm, per-head RMS norm with rotation, gated residuals) had to be
kernels of its own. The same pieces appear in every diffusion transformer (image and music models alike), so they
belong in std (Kaleb, 2026-12-19: anything std-worthy goes to AIL as a PR).

## Decision

1. A module `std.gpu.dit` with one `DitKernels` value and a job builder a kernel: `ln_mod`, `norm_rope`, `add_gated`,
   `swiglu`, `cols`, `half`. Strides, column offsets and `Job.offs` let one buffer hold two streams (text and image
   tokens) and the stacked outputs of a fused product without copies.
2. Plain threadgroup kernels, no SIMD-group operations, so the module runs on Metal and on Vulkan (std.gpu.61) and is
   tested on a software Vulkan device.
3. Non-causal attention reuses `attn_flash_mx`: with the batch placed past the last key and one part spanning exactly
   the keys, nothing is masked. No second flash kernel.

## Rejected alternatives

- **Keep the kernels in each app.** Every diffusion model would carry its own copy, with its own bugs.
- **A non-causal flag on `attn_flash_mx`.** The position trick gives the same result with no change to a tuned kernel.
- **Fuse norm and rotation into the product.** Faster in principle, but ties the module to one product's layout; the
  separate passes are small next to the products.
