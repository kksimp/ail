# Proof kernels on std.lane (ADR 1332, PR 7; kksimp/ail#1647, #1653, #1629)

Kernels for GGUF Q4_0, Q8_0, Q4_K and MLX 4-bit (group 64), plus the `dot_u4i8` reference, written with `std.lane` only.
Each gives the same ints as a scalar loop (the `*_ref` functions). They run on the scalar definitions today and speed up
as the lane lowering lands (PRs 2 to 6).

- `qk/`: the kernels (`q40.ail`, `q80.ail`, `q4k.ail`, `mlx.ail`, shared `common.ail`). Scales and mins are not applied: the
  results are the integer sums a float epilogue would scale. Q4_K returns `[sumi, summs]` per super-block.
- `test*.ail`: `ail test tests/lanes/test_q40.ail` (and the others); `test_q40.ail` is Q4_0.
- `bench.ail`: `ail build tests/lanes/bench.ail -o lanebench && ./lanebench [ROWS [REPS]]` checks each kernel against its
  reference, then prints GMAC/s a core over ROWS x 1536. Target (ADR 1332): 15 GMAC/s a core on x86-64.
- `q80_rows_madd` is not exact (the biased pair saturates `i16`); `q80_madd_limit` documents it.
