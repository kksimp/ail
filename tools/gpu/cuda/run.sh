#!/usr/bin/env bash
# The `--accel` offload on CUDA (ADR 1494, std.gpu.58 with std.gpu.60): every offload and `gpu.Vec` test case built
# with `--accel` (`--accel=marked` for the marked one), run on this host's NVIDIA device with `AIL_GPU=cuda`, must
# print its golden and run at least one kernel on the GPU. With `ptxas` on the path (any CUDA toolkit; never needed
# to run), each kernel's PTX is assembled for sm_50 as a check. Linux (WSL2 included); `run.ps1` is the same on Windows.
# Usage, from the repository root: tools/gpu/cuda/run.sh
set -u
root="$(cd "$(dirname "$0")/../../.." && pwd)"
cd "$root"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
fail=0
for t in gpu_offload_fallback gpu_offload_int gpu_offload_kept_stale gpu_offload_mapped gpu_offload_marked \
    gpu_vec_free gpu_vec_read gpu_vec_small; do
    mode=1
    [ "$t" = gpu_offload_marked ] && mode=marked
    if ! AIL_ACCEL=$mode ./ail build "tests/cases/$t.ail" -o "$work/$t" > "$work/$t.build" 2>&1; then
        echo "FAIL $t: does not build"; cat "$work/$t.build"; fail=1; continue
    fi
    if command -v ptxas > /dev/null && command -v python3 > /dev/null; then
        python3 -I - "$work/$t" <<'PY' || fail=1
import re, subprocess, sys
data = open(sys.argv[1], 'rb').read()
bad = 0
for i, m in enumerate(re.finditer(rb'/\* ptx:\n(.*?)\*/', data, re.S)):
    path = f'{sys.argv[1]}.{i}.ptx'
    open(path, 'wb').write(m.group(1))
    r = subprocess.run(['ptxas', '-arch=sm_50', path, '-o', path + '.cubin'], capture_output=True, text=True)
    if r.returncode != 0:
        print(f'FAIL {sys.argv[1]}: kernel {i} is not valid PTX\n{r.stdout}{r.stderr}')
        bad = 1
sys.exit(bad)
PY
    fi
    AIL_GPU=cuda AIL_PAR_LOG=1 "$work/$t" > "$work/$t.out" 2> "$work/$t.err"
    if ! diff -q "$work/$t.out" "tests/cases/$t.out" > /dev/null; then
        echo "FAIL $t: output differs"; diff "$work/$t.out" "tests/cases/$t.out" | head -20; fail=1
    elif ! grep -q "the GPU" "$work/$t.err"; then
        echo "FAIL $t: no kernel ran on the GPU"; grep "^gpu:" "$work/$t.err" | head -5; fail=1
    else
        echo "ok   $t ($(grep -c 'the GPU' "$work/$t.err") on the GPU)"
    fi
done
command -v ptxas > /dev/null || echo "note: no ptxas; the PTX was not assembled ahead of the run"
if [ "$fail" = 0 ]; then echo "CUDA OFFLOAD GREEN"; else echo "CUDA OFFLOAD RED"; exit 1; fi
