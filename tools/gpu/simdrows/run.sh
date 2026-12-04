#!/usr/bin/env bash
# Offloaded row kernels, one thread a row against a SIMD group a row (ADR 1486), on this Mac's GPU, and mlx's f16 matrix
# times vector at the same shapes when mlx is installed. From the repository root: tools/gpu/simdrows/run.sh
# "rows off the SIMD order" must be 0 in the SIMD build; in the one-thread build it counts rows whose in-order sum differs.
# `AIL_GPU_SIMD` is a build-cache key, so the two builds are two binaries.
set -uo pipefail
cd "$(dirname "$0")/../../.."
export AIL_GPU_MIN=1 AIL_PAR_LOG=1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
echo "== the emitted kernels through the Metal compiler (xcrun metal)"
./ail run compiler gpu-msl tests/msl/simd.ail > "$tmp/simd.txt"
python3 - "$tmp/simd.txt" "$tmp" <<'PY'
import re, sys
name, body = None, []
def flush():
    if name and body:
        open(f"{sys.argv[2]}/{name}.metal", "w").write("\n".join(body) + "\n")
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    m = re.match(r"^(\w+): (not )?offloaded", line)
    if m:
        flush(); name, body = (m.group(1) if not m.group(2) else None), []; continue
    if not line.startswith("// arg"):
        body.append(line)
flush()
PY
for f in "$tmp"/*.metal; do
    if xcrun -sdk macosx metal -c "$f" -o "${f%.metal}.air" 2> "$tmp/err.txt"; then echo "compiled $(basename "$f")"
    else echo "METAL ERROR $(basename "$f")"; cat "$tmp/err.txt"; fi
done
for side in one simd chunk; do
    if [ $side = one ]; then echo "== one thread a row (AIL_GPU_SIMD=0)"; export AIL_GPU_SIMD=0
    elif [ $side = simd ]; then echo "== a SIMD group a row, lane-stride steps"; unset AIL_GPU_SIMD
    else echo "== a SIMD group a row, a contiguous block of steps a lane (AIL_GPU_SIMD=chunk)"; export AIL_GPU_SIMD=chunk; fi
    AIL_ACCEL=marked ./ail run tools/gpu/simdrows/bench.ail 2> "$tmp/log.txt"
    echo "offload decisions:"; sed -e 's/.*-> //' "$tmp/log.txt" | sort | uniq -c
    grep -v ' -> ' "$tmp/log.txt" | head -20
done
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
