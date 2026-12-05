#!/usr/bin/env bash
# #2224 benchmark (ADR 1516): parked tasks under Allium's three loads, parking off and on.
# Usage: tools/native-net/park/run.sh [CONNS]   (default 10000; Linux and macOS; on macOS the peak is the last RSS)
set -euo pipefail
cd "$(dirname "$0")/../../.."
N=${1:-10000}
ulimit -n $((N + N / 2 + 1000)) 2>/dev/null || { echo "need ulimit -n >= $((N + N / 2 + 1000))"; exit 1; }
dir=$(mktemp -d)
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$dir"' EXIT
./ail build tools/native-net/park/server.ail -o "$dir/server"
client=tools/native-net/park/client.py
for mode in 0 1; do
    AIL_PARK=$mode "$dir/server" 0 2> "$dir/ready" &
    pid=$!
    for _ in $(seq 100); do grep -q ready "$dir/ready" && break; sleep 0.1; done
    port=$(sed -n 's/^ready .*:\([0-9]*\)$/\1/p' "$dir/ready")
    echo "== AIL_PARK=$mode"
    python3 "$client" "$port" "$pid" idle "$N" 10 || echo "row idle failed"
    python3 "$client" "$port" "$pid" slow 0 64 5 || echo "row slow failed"
    python3 "$client" "$port" "$pid" slow 1000 64 5 || echo "row slow failed"
    python3 "$client" "$port" "$pid" proxy $((N / 2)) || echo "row proxy failed"
    kill "$pid"; wait "$pid" 2>/dev/null || true
done
echo "== park and resume cost (AIL_THREADS=1, 1000 tasks x 100 sleeps of 1 ms, 9 frames deep)"
./ail build tools/native-net/park/cost.ail -o "$dir/cost"
TIMEFORMAT="cpu user %U sys %S wall %R (divide by 100000 parks)"
time AIL_THREADS=1 "$dir/cost" 1000 100
