#!/usr/bin/env bash
# The prompt pass times that issues 2144, 2494 and 2508 need, in one log to paste into them. On a Mac, or a Linux
# host with an NVIDIA card or Vulkan:  tools/gpu/layer/issue-times.sh
# The model is made up in Qwen 1.5B's shapes, so only the times count. Quit other GPU work first.
#   1. batches of 1 to 8 tokens with each dispatch timed (2144: where the fixed cost of a short pass goes)
#   2. batches of 1 to 64 tokens and a 512 token prompt, MLX-shaped 4-bit and Q4_K_M weights (2144, 2494, 2508)
#   3. prompts of 1024 and 2048 tokens, MLX-shaped weights (2494)
# LAYERS=2 makes a quick trial run; the numbers that count are the default 28.
set -uo pipefail
cd "$(dirname "$0")/../../.."
layers=${LAYERS:-28}
log=gpu-issue-times.log
run() {
    echo "== $*"
    env "$@" ./ail run tools/gpu/layer/layer.ail decoder-bench 64 "$layers" -1 || echo "FAILED: $*"
}
hosts=("")
[ "$(uname)" = Linux ] && hosts=(AIL_GPU=cuda AIL_GPU=vulkan)
{
    git log --oneline -1
    uname -sm
    for h in "${hosts[@]}"; do
        h=${h:-AIL_GPU=}
        run "$h" AIL_BENCH_SMALL=1 AIL_GPU_PREFILL_TIMING=1
        run "$h" AIL_BENCH_KQ=0
        run "$h" AIL_BENCH_KQ=1
        run "$h" AIL_BENCH_KQ=0 AIL_BENCH_PROMPT=1024
        run "$h" AIL_BENCH_KQ=0 AIL_BENCH_PROMPT=2048
    done
} 2>&1 | tee "$log"
echo "Saved to $log"
