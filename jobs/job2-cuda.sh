#!/bin/bash
# Job 2 (kksimp/ail#2881, #2872): std.gpu on the RTX 3070 before and after ADR 1661. From WSL2 on Eva's PC:
#   bash job2-cuda.sh REPO OUTDIR SHA      Pushes nothing. About 20 minutes, mostly the build.
set -u
repo=$(cd "$1" && pwd); mkdir -p "$2"; out=$(cd "$2" && pwd); S=$3
cd "$repo" && git fetch -q origin claude/project-thread-nq3khy
[ -d "$out/w" ] || git worktree add -q --detach "$out/w" "$S" || exit 1
cd "$out/w" && git checkout -q --detach "$S"; git log -1 --format=%H; nvidia-smi -L
./ail check std/gpu/gpu.ail 2>&1 | head -40
./ail check std/gpu/ptx.ail 2>&1 | head -40
export AIL_GPU=cuda
echo "== the std.gpu cases on CUDA"
for t in tests/cases/std_gpu_*.ail; do
    b=$(basename "$t" .ail); [ -f "tests/cases/$b.out" ] || continue
    if timeout 600 ./ail run "$t" > "$out/$b.out" 2> "$out/$b.err" && diff -q "$out/$b.out" "tests/cases/$b.out" > /dev/null; then echo "ok $b"
    else echo "FAIL $b"; head -c 1500 "$out/$b.err"; diff "$out/$b.out" "tests/cases/$b.out" | head -5; fi
done
echo "== a mixture-of-experts step"
./ail build tools/gpu/cuda/moebench.ail -o "$out/moe" || exit 1
for r in 1 2; do
    echo "-- old paths"; AIL_CUDA_BLOCK=0 AIL_CUDA_STAGE=0 AIL_GPU_REPLAY_SLOTS=1 "$out/moe"
    echo "-- staging only"; AIL_CUDA_BLOCK=0 "$out/moe"
    echo "-- blocks and staging, one graph"; AIL_GPU_REPLAY_SLOTS=1 "$out/moe"
    echo "-- all"; "$out/moe"
done
echo "-- old paths, each run's launch and device time"; AIL_GPU_CU_TIMING=1 AIL_CUDA_BLOCK=0 AIL_CUDA_STAGE=0 "$out/moe" 2>&1 | grep 'cuda run' | tail -6
echo "-- one run job by job"; AIL_GPU_CU_TIMING=2 AIL_CUDA_BLOCK=0 "$out/moe" 2>&1 | grep -A12 'cuda run' | tail -13
echo "-- argument blocks, job by job"; AIL_GPU_CU_TIMING=2 "$out/moe" 2>&1 | grep -A12 'cuda run' | tail -13
echo "== the block kernels alone"; ./ail run tools/gpu/cuda/bench.ail
echo "== one more dispatch (#2872)"
./ail build tools/gpu/cuda/dispatch.ail -o "$out/dispatch" || exit 1
for r in 1 2; do
    echo "-- before"; AIL_CUDA_BLOCK=0 AIL_CUDA_STAGE=0 AIL_GPU_REPLAY_SLOTS=1 "$out/dispatch"
    echo "-- after"; "$out/dispatch"
done
echo "-- after, job by job"; AIL_CUDA_GRAPH=0 "$out/dispatch"
echo "-- after, where a replayed run's time goes"
AIL_GPU_CU_TIMING=3 "$out/dispatch" 2>&1 | awk '/cuda replay/ { c[$3]++; if (c[$3] % 25 == 10) print }'
echo "-- the same for the mixture-of-experts step"; AIL_GPU_CU_TIMING=3 "$out/moe" 2>&1 | grep 'cuda replay' | tail -8
