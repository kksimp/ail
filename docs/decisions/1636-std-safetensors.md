# 1636. `std.safetensors`: the safetensors weight file read in place

- **Status:** Accepted (experimental; number provisional until the integrator assigns one)
- **Date:** 2026-12-19
- **Decided by:** AI (delegated, ADR 0076)
- **Topic:** 17 — Standard library
- **Spec rules:** `std.safetensors.1`-`6` ([std-safetensors.md](../spec/std-safetensors.md))

## Context

Every model runner written in AIL reads safetensors files: ail-llm's MLX
folders, and its speech, source-splitting, image and music models each carry
their own reader (four copies by 2026-12-19). Each copy parses the JSON header
by hand and checks less than the others; none rejects a tensor whose byte range
disagrees with its shape. The format is small and fixed, so one checked reader
belongs in std (Kaleb, 2026-12-19: anything an app writes that should be std
goes to AIL as a PR).

## Decision

1. `safetensors.read(file bytes)` parses and checks the header and returns a
   `Header` of `Entry` records (name, dtype text, shape, absolute `start`,
   `len`) plus the `__metadata__` pairs. The caller owns the bytes, normally
   `fs.map(path)`, so nothing is copied and pages are touched only when read.
2. Every byte range is checked against the file and against shape × dtype size,
   so a later `data` or `floats` cannot go out of range or misread a tensor.
3. `e.floats(file)` widens F64, F32, F16 and BF16 exactly; integer and 8-bit
   float dtypes are left to `data` and the existing `bytes` readers.
4. The dtype stays the header's text rather than an enum, so a dtype a later
   writer adds is reported by name instead of failing the enum's parse.
5. The struct is `Entry`, not `Tensor`: `Tensor` is the built-in `std.tensor`
   type and is resolved before module names.

## Rejected alternatives

- **Return tensors as `std.tensor` values.** Copies every tensor and fixes one
  element type; model runners keep weights packed or quantized and read them in
  place.
- **Read from a path (`read(path)`).** Hides the map and its lifetime; a
  caller that drops pages after packing (ail-llm frees a file range once it is
  repacked) needs the bytes itself.
- **A writer in the same PR.** No AIL program writes the format yet; it can
  follow when one does.
- **Validate overlap between entries.** Costs a sort per file and no known
  writer produces overlap; a corrupt overlap still cannot read out of bounds.
