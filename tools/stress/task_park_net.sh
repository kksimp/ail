#!/usr/bin/env bash
# Stress for #2523: tests/native/threads1/task_park_net.ail under CPU oversubscription. PAR copies
# run at once pinned to CPUS (Linux `taskset`), ROUNDS times; a copy still running after LIMIT seconds
# is a hang. 300 tasks connect at once to one listener: with a backlog of 128 the burst overflowed
# the accept queue and SYN-cookie connections were lost (12 copies on 2 CPUs hung within 2 rounds).
# Usage: tools/stress/task_park_net.sh [ROUNDS] [PAR] [CPUS]
set -u
cd "$(dirname "$0")/../.."
rounds=${1:-20}
par=${2:-12}
cpus=${3:-0,1}
limit=${LIMIT:-20}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
./ail build tests/native/threads1/task_park_net.ail -o "$tmp/t" >/dev/null 2>&1 || { echo "build failed"; exit 2; }
pin=()
command -v taskset >/dev/null && pin=(taskset -c "$cpus")
fail=0
for ((r = 1; r <= rounds; r++)); do
  pids=()
  for ((j = 1; j <= par; j++)); do
    ${pin[@]+"${pin[@]}"} "$tmp/t" >"$tmp/out.$j" 2>&1 &
    pids+=($!)
  done
  for ((s = 0; s < limit; s++)); do
    alive=0
    for p in "${pids[@]}"; do kill -0 "$p" 2>/dev/null && alive=1; done
    [ "$alive" = 0 ] && break
    sleep 1
  done
  for ((j = 1; j <= par; j++)); do
    p=${pids[$((j - 1))]}
    if kill -0 "$p" 2>/dev/null; then
      kill -9 "$p" 2>/dev/null
      echo "HANG round $r copy $j"
      fail=$((fail + 1))
      wait "$p" 2>/dev/null
      continue
    fi
    wait "$p" 2>/dev/null
    if ! cmp -s "$tmp/out.$j" tests/native/threads1/task_park_net.out; then
      echo "WRONG round $r copy $j: $(head -c 200 "$tmp/out.$j")"
      fail=$((fail + 1))
    fi
  done
done
[ "$fail" = 0 ] && echo "all $((rounds * par)) runs finished" || { echo "$fail failed"; exit 1; }
