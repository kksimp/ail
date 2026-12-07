#!/usr/bin/env bash
# Builds one program again and again with the tree's stage-2 compiler, several
# builds at once, to catch a compiler run that goes wrong only now and then
# (kksimp/ail#2454: invalid MIR after inlining, once, under load). Every build
# is cold (its own AIL_CACHE_DIR) and is the gate's: `prepare`, as `ail run`
# builds. The settings rotate per build: the default collector,
# AIL_GC_VERIFY=snapshot (a reachable object left unmarked exits 70),
# AIL_GC_VERIFY=1 (a bad header or free list exits 70) and AIL_GC_GROWTH=50
# (more collections, at other points). None of them changes the executable, so
# every build must give the first one's bytes: a build that fails, or gives
# other bytes, keeps its log and executable in OUT.
#
#   tools/stress/build_repeat.sh [RUNS] [JOBS] [PROGRAM]
#     RUNS     builds in all (default 40)      JOBS  builds at once (default 4)
#     PROGRAM  default tests/cases/packages/guide_names
#   LOAD=N     also keep N busy loops running (default 0)
#   LIMIT=S    seconds per build before it is killed and counted (default 1200)
#   OUT=DIR    where failures are kept (default $TMPDIR/ail-build-repeat)
# Prints one line per build and a summary; exit 1 on any failure or difference.
set -u
cd "$(dirname "$0")/../.."
runs=${1:-40}
jobs=${2:-4}
prog=${3:-tests/cases/packages/guide_names}
limit=${LIMIT:-1200}
out=${OUT:-${TMPDIR:-/tmp}/ail-build-repeat}
mkdir -p "$out"
work=$(mktemp -d)
loads=()
cleanup() {
  for p in ${loads[@]+"${loads[@]}"}; do kill "$p" 2>/dev/null; done
  rm -rf "$work"
}
trap cleanup EXIT

# The stage-2 compiler, built now when the tree has changed (ADR 1208).
./ail check examples/hello.ail >/dev/null || { echo "could not build .native/ail"; exit 2; }
native=$PWD/.native/ail
sum() { if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -c1-16; else shasum -a 256 "$1" | cut -c1-16; fi; }

for ((k = 0; k < ${LOAD:-0}; k++)); do
  ( while :; do :; done ) &
  loads+=($!)
done

settings=("" "AIL_GC_VERIFY=snapshot" "AIL_GC_VERIFY=1" "AIL_GC_GROWTH=50")

# One build: number $1. Writes "N SETTING STATUS SUM SECONDS" to $work/res.N.
build_one() {
  local n=$1 d="$work/b$1" set=${settings[$(($1 % 4))]} t0 rc exe s
  mkdir -p "$d"
  t0=$(date +%s)
  env $set AIL_CACHE_DIR="$d/cache" AIL_ROOT="$PWD" AIL_COMPILER="$PWD/compiler" \
    "$native" prepare "$prog" >"$d/log" 2>&1 &
  local pid=$!
  # The watcher's own sleep goes with it, so no stray process holds the output open.
  ( sleep "$limit" & s=$!; trap 'kill $s 2>/dev/null; exit 0' TERM; wait $s; kill -9 "$pid" 2>/dev/null ) >/dev/null 2>&1 &
  local w=$!
  wait "$pid"; rc=$?
  kill "$w" 2>/dev/null; wait "$w" 2>/dev/null
  exe=$(grep -v '^note\|^warning\|^error' "$d/log" | tail -n 1)
  s=none
  if [ "$rc" = 0 ] && [ -f "$exe" ]; then s=$(sum "$exe"); cp "$exe" "$d/exe"; fi
  echo "$n ${set:-default} $rc $s $(($(date +%s) - t0))" >"$work/res.$n"
  rm -rf "$d/cache"
}

# JOBS workers, each taking every JOBS-th build.
worker() {
  local n
  for ((n = $1; n < runs; n += jobs)); do build_one "$n"; cat "$work/res.$n"; done
}
pids=()
for ((j = 0; j < jobs; j++)); do worker "$j" & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done

ref=$(cat "$work/res.0" | cut -d' ' -f4)
bad=0
for ((n = 0; n < runs; n++)); do
  read -r _ set rc s _ <"$work/res.$n"
  if [ "$rc" != 0 ] || [ "$s" != "$ref" ]; then
    bad=$((bad + 1))
    keep="$out/build-$n-$(date +%s)"
    mkdir -p "$keep"
    cp "$work/b$n/log" "$keep/log"
    [ -f "$work/b$n/exe" ] && cp "$work/b$n/exe" "$keep/exe"
    echo "FAIL build $n ($set): exit $rc, bytes $s (first build $ref); kept in $keep"
    grep -m 5 'error\[' "$work/b$n/log"
  fi
done
echo "$runs builds of $prog, $jobs at once, load ${LOAD:-0}: $bad failed or differed"
[ "$bad" = 0 ]
