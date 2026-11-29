# Sourced by mac-gate.sh: how many gate workers may run now, from free memory, the swap trend and the load.
#   gate_width CEILING   prints the width (1..CEILING) and sets GATE_WIDTH_WHY (a short reason for the log)
#   gate_hold            returns 0 when no NEW job may start (swap growing or load too high); running jobs are never touched
# Policy (the Mac was crashed twice on 2026-11-27 by too many jobs; it also runs the MLX training job, which is never signalled):
#   width = (reclaimable MB - GATE_RESERVE_MB) / GATE_MB_PER_JOB, at least 1, at most CEILING. Reclaimable is free +
#   inactive + speculative pages on macOS (MemAvailable on Linux). Memory the training job already holds is not
#   reclaimable, so it is already subtracted. One worker always runs (the gate must finish); only NEW starts wait.
#   Swap used rising by GATE_SWAP_GROW_MB (default 64) since the last sample holds new starts for GATE_HOLD_S (30) seconds.
#   Load average (1 min) at or above GATE_LOAD_MAX (default 6) holds new starts. Tight memory (width 1) is the old floor.
# Tests: GATE_FAKE_FREE_MB, GATE_FAKE_SWAP_MB, GATE_FAKE_LOAD replace the readings. bash 3.2 and Linux sh-compatible.
GATE_MB_PER_JOB=${GATE_MB_PER_JOB:-1024}
GATE_RESERVE_MB=${GATE_RESERVE_MB:-3072}
GATE_SWAP_GROW_MB=${GATE_SWAP_GROW_MB:-64}
GATE_HOLD_S=${GATE_HOLD_S:-30}
GATE_LOAD_MAX=${GATE_LOAD_MAX:-6}
_gw_prev_swap=""; _gw_hold_until=0

gate_free_mb() {
  if [ -n "${GATE_FAKE_FREE_MB:-}" ]; then echo "$GATE_FAKE_FREE_MB"; return; fi
  if [ -r /proc/meminfo ]; then awk '/^MemAvailable:/ {print int($2/1024)}' /proc/meminfo; return; fi
  vm_stat 2>/dev/null | awk '/page size of/ {ps=$8} /^Pages free/ {f=$3} /^Pages inactive/ {i=$3} /^Pages speculative/ {s=$3}
    END { if (ps == 0) ps = 16384; print int((f + i + s) * ps / 1048576) }'
}
gate_swap_mb() {
  if [ -n "${GATE_FAKE_SWAP_MB:-}" ]; then echo "$GATE_FAKE_SWAP_MB"; return; fi
  if [ -r /proc/meminfo ]; then awk '/^SwapTotal:/ {t=$2} /^SwapFree:/ {f=$2} END {print int((t-f)/1024)}' /proc/meminfo; return; fi
  sysctl -n vm.swapusage 2>/dev/null | awk '{for (i = 1; i <= NF; i++) if ($i == "used") {v = $(i+2); sub(/M.*/, "", v); print int(v)}}'
}
gate_load() {
  if [ -n "${GATE_FAKE_LOAD:-}" ]; then echo "$GATE_FAKE_LOAD"; return; fi
  if [ -r /proc/loadavg ]; then awk '{print int($1)}' /proc/loadavg; return; fi
  sysctl -n vm.loadavg 2>/dev/null | awk '{print int($2)}'
}
gate_hold() { # also advances the swap trend; call it once per pool tick
  now=$(date +%s); swap=$(gate_swap_mb); swap=${swap:-0}; load=$(gate_load); load=${load:-0}
  if [ -n "$_gw_prev_swap" ] && [ $((swap - _gw_prev_swap)) -ge "$GATE_SWAP_GROW_MB" ]; then _gw_hold_until=$((now + GATE_HOLD_S)); fi
  _gw_prev_swap=$swap
  if [ "$now" -lt "$_gw_hold_until" ]; then GATE_WIDTH_WHY="hold: swap grew"; return 0; fi
  if [ "$load" -ge "$GATE_LOAD_MAX" ]; then GATE_WIDTH_WHY="hold: load $load"; return 0; fi
  return 1
}
gate_width() {
  ceil=${1:-4}; free=$(gate_free_mb); free=${free:-0}
  w=$(( (free - GATE_RESERVE_MB) / GATE_MB_PER_JOB ))
  [ "$w" -gt "$ceil" ] && w=$ceil
  [ "$w" -lt 1 ] && w=1
  GATE_WIDTH_WHY="free ${free}MB"
  echo "$w"
}
