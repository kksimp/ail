#!/usr/bin/env bash
# Machine job for kksimp/ail#2897 (std.gpu.conv 2-D, on top of #2784). From the repo root: tools/job2897/job.sh linux|mac|cuda
# Every step runs even if one before it fails; the summary at the end lists each step and its result.
set -u
cd "$(git rev-parse --show-toplevel)"
export AIL_FIX=0
mode=${1:?linux, mac or cuda}
log=$(mktemp -d)
sum=""
step() {
    local name=$1; shift
    echo "=== $name"
    if "$@" >"$log/out" 2>&1; then sum="$sum\nok    $name"; tail -30 "$log/out"; else sum="$sum\nFAIL  $name"; tail -80 "$log/out"; fi
}
one() { # FILE.ail: its output against FILE.out
    ./ail run "$1" >"$log/got" 2>"$log/err" || { cat "$log/got" "$log/err"; return 1; }
    diff "${1%.ail}.out" "$log/got"
}
clean() { # FILE.ail: `ail check` with nothing but the missing `main` of a std module
    ./ail check "$1" >"$log/chk" 2>&1
    grep 'error\[' "$log/chk" | grep -v 'mod.main.1' || return 0
    cat "$log/chk"; return 1
}
files="std/gpu/conv.ail tests/cases/std_gpu_conv2d.ail tools/gpu/layer/conv2dbench.ail"
if [ "$mode" = linux ]; then
    step "2-D kernel as C++" tools/gpu/test_conv2d.sh
    step "dense kernels as C++" tools/gpu/test_dense.sh
    step "check std" clean std/gpu/conv.ail
    step "check bench" ./ail check tools/gpu/layer/conv2dbench.ail
    # the layout this formatter wants, to copy back into the branch
    cp std/gpu/conv.ail "$log/a"; cp tests/cases/std_gpu_conv2d.ail "$log/b"; cp tools/gpu/layer/conv2dbench.ail "$log/c"
    # shellcheck disable=SC2086
    ./ail fmt $files >/dev/null 2>&1
    echo "=== FMT PATCH"; git diff -- $files | cut -c1-400; echo "=== END FMT PATCH"
    cp "$log/a" std/gpu/conv.ail; cp "$log/b" tests/cases/std_gpu_conv2d.ail; cp "$log/c" tools/gpu/layer/conv2dbench.ail
    step "card coverage" python3 -I tools/check-card-coverage.py
    step "grammar" python3 -I tools/check-grammar.py
fi
step "case std_gpu_conv2d" one tests/cases/std_gpu_conv2d.ail
step "case std_gpu_dense" one tests/cases/std_gpu_dense.ail
step "case std_gpu_conv" one tests/cases/std_gpu_conv.ail
if [ "$mode" = mac ]; then
    step "bench Metal, 2-D convolution" ./ail run tools/gpu/layer/conv2dbench.ail
    step "bench Metal, dense" ./ail run tools/gpu/layer/densebench.ail
fi
if [ "$mode" = cuda ]; then
    sed 's/gpu\.open()/gpu.open_cuda()/' tests/cases/std_gpu_conv2d.ail >"$log/cuda_conv2d.ail"
    cp tests/cases/std_gpu_conv2d.out "$log/cuda_conv2d.out"
    step "case on CUDA" one "$log/cuda_conv2d.ail"
    sed 's/gpu\.open()/gpu.open_cuda()/' tests/cases/std_gpu_dense.ail >"$log/cuda_dense.ail"
    cp tests/cases/std_gpu_dense.out "$log/cuda_dense.out"
    step "dense case on CUDA" one "$log/cuda_dense.ail"
    step "bench CUDA, dense" ./ail run tools/gpu/layer/densebench.ail cuda
    step "bench CUDA" ./ail run tools/gpu/layer/conv2dbench.ail cuda
    step "bench CUDA, no tensor cores" env AIL_GPU_CUDA_MMA=0 ./ail run tools/gpu/layer/conv2dbench.ail cuda
fi
printf '\n=== SUMMARY %s %s%b\n' "$mode" "$(git rev-parse --short HEAD)" "$sum"
case "$sum" in *FAIL*) exit 1 ;; esac
