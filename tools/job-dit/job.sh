#!/usr/bin/env bash
# Checks and times kksimp/ail#2901 and #2902. From the repo root: `bash tools/job-dit/job.sh linux` (no GPU needed: the
# kernels as C++, the build, check, fmt) or `bash tools/job-dit/job.sh mac` (the Metal tests, then the timings).
set -uo pipefail
cd "$(dirname "$0")/../.."
fail=0
step() {
    echo "== $*"
    "$@" || { echo "FAILED: $*"; fail=1; }
}
files="std/gpu/quant.ail tests/cases/std_gpu_flash_mx.ail tests/cases/std_gpu_gemmf.ail tools/gpu/layer/ditbench.ail"
case "${1:-}" in
linux)
    step python3 tools/gpu/gen_quant_msl.py --check
    step bash tools/gpu/test_flashmx.sh
    step bash tools/gpu/test_gemmx.sh
    for f in $files; do
        step ./ail fmt "$f"
        [ "$f" = std/gpu/quant.ail ] || step ./ail check "$f"
    done
    echo "== fmt changes"
    git diff
    for c in std_gpu_flash_mx std_gpu_gemmf std_gpu_flash; do
        step sh -c "./ail run tests/cases/$c.ail | diff - tests/cases/$c.out"
    done
    step python3 tools/check-doc-links.py
    step python3 tools/check-doc-snippets.py
    step python3 tools/check-card-coverage.py
    ;;
mac)
    for c in std_gpu_flash_mx std_gpu_gemmf; do
        step sh -c "./ail run tests/cases/$c.ail | diff - tests/cases/$c.out"
    done
    step ./ail run tools/gpu/layer/ditbench.ail "${2:-10}"
    ;;
*)
    echo "usage: job.sh linux|mac [REPS]" >&2
    exit 2
    ;;
esac
[ $fail = 0 ] && echo "JOB GREEN $(git rev-parse --short HEAD)" || echo "JOB RED"
exit $fail
