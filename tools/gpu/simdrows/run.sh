#!/usr/bin/env bash
# Offloaded row kernels, one thread a row against a SIMD group a row (ADR 1486), on this Mac's GPU, and mlx's f16 matrix
# times vector at the same shapes when mlx is installed. From the repository root: tools/gpu/simdrows/run.sh
# "rows off the SIMD order" must be 0 in the SIMD build; in the one-thread build it counts rows whose in-order sum differs.
set -uo pipefail
cd "$(dirname "$0")/../../.."
export AIL_GPU_MIN=1
echo "== one thread a row (AIL_GPU_SIMD=0)"
AIL_GPU_SIMD=0 AIL_ACCEL=marked ./ail run tools/gpu/simdrows/bench.ail
echo "== a SIMD group a row"
AIL_ACCEL=marked ./ail run tools/gpu/simdrows/bench.ail
echo "== mlx f16 matrix times vector"
python3 - <<'PY' || echo "mlx not available"
import time, mlx.core as mx
for rows, cols in [(1536, 1536), (8960, 1536), (1536, 8960), (151936, 1536)]:
    w = (mx.random.uniform(shape=(rows, cols)) - 0.5).astype(mx.float16)
    x = mx.random.uniform(shape=(cols,)).astype(mx.float16)
    mx.eval(w, x)
    ts = []
    for _ in range(15):
        t0 = time.perf_counter(); y = w @ x; mx.eval(y); ts.append((time.perf_counter() - t0) * 1e6)
    ts.sort()
    print(f"{rows} x {cols}: median {ts[len(ts)//2]:.0f} us, best {ts[0]:.0f} us")
PY
