#!/usr/bin/env bash
# The Mac gate in one command, printing only what failed (ADR 0842).
#   tools/gate/mac-gate.sh [SUITE...]    from the repository root, on the branch under test. With no SUITE: on macOS the
#                                        final list (--final), on any other host every suite (--full) (ADR 1658).
#   tools/gate/mac-gate.sh --full        every suite of tools/gate/suites.txt; on the Mac for a tag or a GitHub release.
#   tools/gate/mac-gate.sh --final       the Mac's final gate (ADR 1577): only the suites of tools/gate/mac-final.txt (macOS
#                                        and ARM64 programs); the full suites ran green on the same head on Linux and Windows.
#   tools/gate/mac-gate.sh --changed [BASE]  partial gate: only the suites tools/gate/changed-suites.sh names for the diff against
#                                        BASE (default origin/main). FULL (the gate's runner, seed or entry points, or an unlisted
#                                        path) runs everything; on macOS it runs the final list, and a partial list leaves out the
#                                        suites that are not in it (named in the output: they run on Linux and Windows).
#                                        The verdict says PARTIAL. Not for a seed, a tag or the release gate (ADR 0925).
#   tools/gate/mac-gate.sh --failed      only the suites that were red in the last run (their gate_*.rc files); for a
#                                        fix that touches nothing but what those suites read. The release gate is a full run.
#   tools/gate/mac-gate.sh --list ...    print the suites the other arguments select, one per line, and run nothing.
# Native only (ADR 0865): runs gate.ail's suites, which build and run everything with
# the native compiler, and prints one line per failing test plus the first 3 lines of
# its message. The self-host stage T runs only on request (gate.ail selfhost). Silence means green:
# the last line is `GATE GREEN` or `GATE RED (N failures)`. Full logs stay in
# $TMPDIR/ail-gate/*.log for a look when a failure needs more.
set -u
cd "$(git rev-parse --show-toplevel)"
# A std.app program (examples/app_todo.ail) would open the host's window and wait for ever on this Mac:
# a host path that doesn't exist makes `app.run` fail at once instead.
export AIL_APP_HOST="${AIL_APP_HOST:-/nonexistent/ail-app-host}"
out="${TMPDIR:-/tmp}/ail-gate"; mkdir -p "$out"; fails=0
host=${GATE_FAKE_OS:-$(uname -s)}
# What to run: `$@` ends up as the suite names, and mode says which list they are (names, full, final, partial, failed).
list=""; [ "${1:-}" = --list ] && { list=1; shift; }
say() { if [ -n "$list" ]; then echo "$*" >&2; else echo "$*"; fi; } # --list keeps stdout to the suites
mode=names; partial=""; final=""
case "${1:-}" in
  "") if [ "$host" = Darwin ]; then mode=final; else mode=full; fi ;;
  --full | --final) mode=${1#--}; shift; [ $# -eq 0 ] || { say "RED --$mode takes no suite names"; exit 1; } ;;
  --changed)
    shift; b=origin/main; [ $# -gt 0 ] && { b=$1; shift; }
    want=$(tools/gate/changed-suites.sh "$b")
    if [ "$want" != FULL ]; then mode=partial
    elif [ "$host" = Darwin ]; then say "changed paths need the FULL gate: on the Mac that is the final list, and the full suites must be green on Linux and Windows"; mode=final
    else say "changed paths need the FULL gate"; mode=full; fi ;;
  # The suites whose last run was red (a missing or non-zero .rc), read before the old logs are cleared.
  --failed)
    mode=failed; red=""
    for rc in "$out"/gate_*.rc; do
      [ -f "$rc" ] || continue
      [ "$(cat "$rc")" = 0 ] && continue
      n=${rc##*/gate_}; n=${n%.rc}; red="$red $(cat "$out/gate_$n.name" 2>/dev/null || echo "$n")"
    done
    [ -n "$red" ] || { say "no red suites in the last run (logs in $out)"; exit 0; }
    set -- $red ;;
  -*) say "RED unknown option $1 (see the top of tools/gate/mac-gate.sh)"; exit 1 ;;
esac
mac_list=$(grep -v '^#' tools/gate/mac-final.txt)
for s in $mac_list; do grep -qx "$s" tools/gate/suites.txt || { say "RED mac-final.txt names $s, which suites.txt doesn't have"; exit 1; }; done
case $mode in
  full) set -- $(grep -v '^#' tools/gate/suites.txt) ;;
  final) set -- $mac_list; final=1; say "FINAL gate: the Mac half (tools/gate/mac-final.txt)" ;;
  partial)
    partial=1; on=""; off=""
    if [ "$host" != Darwin ]; then on=" $want"
    else # in the order of the final list, whose first suite is a short one
      for s in $mac_list selfhost1; do case " $want " in *" $s "*) on="$on $s" ;; esac; done
      for s in $want; do case "$on " in *" $s "*) ;; *) off="$off $s" ;; esac; done
    fi
    [ -z "$off" ] || say "NOT ON THE MAC (run on Linux and Windows):$off"
    [ -n "$on" ] || { say "GATE GREEN (PARTIAL: no changed path has a suite that needs the Mac; nothing ran)"; exit 0; }
    say "PARTIAL gate:$on"; set -- $on ;;
esac
if [ -n "$list" ]; then printf '%s\n' "$@"; exit 0; fi
native_suites="$*"
# Self-host stage 1: the native compiler must build from compiler/main.ail. nativex reuses it (NATIVE_COMPILER), so this is
# not an extra build; a failure is red here and in nativex. It runs as one more job of the pool below (`selfhost1`), next
# to the suites, and nativex starts only after it.
# The gate in AIL (RR-4): the program suites without cargo. The native run programs are nativex's.
# The parallel suite checked the interpreter's thread-pool log (AIL_PAR_LOG) and is dropped with the interpreter; native `par` is
# nativex's par_basic and par_overflow.
# D3/D5: every suite runs on ./ail; there is no Rust binary and no cargo.
# The suites, GATE_JOBS at a time (default: one per core, at most 4; GATE_JOBS=1 is one after another). Each suite is its
# own gate.ail run with its own TMPDIR and log (gate_NAME.log), so no two share a scratch tree. The first runs alone, so
# gate.ail is built once and the rest start from the build cache. nativex starts one process per core itself, so it runs
# alone after the others. Nothing in the gate edits the compiler's sources, so the `ail` calls the suites make skip the
# scan for sources newer than .native/ail (AIL_NATIVE_FRESH). times.log has the seconds each suite took, slowest first;
# suites.log is every suite's log in order. No `wait -n`: the Mac's bash is 3.2.
# A first build, before AIL_NATIVE_FRESH is set, so `ail` brings .native/ail up to date with the sources (it does that scan
# on the first call): the build of arith.ail is also the "native binaries start" check at the end.
# The gate's own build cache, kept between runs but apart from ~/.cache/ail/build: another job's `ail` (a lane, a bench,
# a second gate) trims the shared cache by recency and could drop an entry a suite is about to run (the flaky `pe`).
export AIL_CACHE_DIR="${AIL_CACHE_DIR:-$out/cache}"
arith_ok=1
./ail build tests/native/run/arith.ail -o "$out/hello" >/dev/null 2>&1 || arith_ok=0
export AIL_NATIVE_FRESH=1
# fix.auto.3 (ADR 1130): the suites check programs that are wrong on purpose, so no command writes a certain fix into them.
export AIL_FIX=0
# check.tests.6 (ADR 1190): a suite's `ail check` checks only.
export AIL_CHECK_TESTS=0
# The ARM64 programs that need a dynamic loader run under qemu-user, which looks for it here (package libc6-arm64-cross).
if [ -z "${QEMU_LD_PREFIX:-}" ] && [ -d /usr/aarch64-linux-gnu ]; then export QEMU_LD_PREFIX=/usr/aarch64-linux-gnu; fi
# GATE_JOBS=N fixes the width. Otherwise it is dynamic (tools/gate/gate-width.sh): from free memory, the swap trend and the
# load, between 1 and a ceiling of one per core, at most GATE_JOBS_MAX (8 on macOS, else 6). The MLX training job is never touched.
# shellcheck source=tools/gate/gate-width.sh
. tools/gate/gate-width.sh
jobs=${GATE_JOBS:-}; dynamic=0
case "$jobs" in '' | *[!0-9]* | 0)
  dynamic=1; jobs=$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2); [ "$jobs" -gt "$GATE_JOBS_MAX" ] && jobs=$GATE_JOBS_MAX ;; esac
maxw=0; hold_ticks=0
base=${TMPDIR:-/tmp}; base=${base%/}
rm -f "$out"/gate_*.log "$out"/gate_*.rc "$out"/gate_*.name "$out/times.unsorted"
# GATE_PREBUILT_COMPILER=PATH (tools/gate/fanout.sh): the stage-1 native compiler was built once for this head and the
# cache holds it (its build is the `selfhost1` check, recorded green in the cache manifest). Use it instead of building
# it again: no `selfhost1` job runs here, and nativex reuses the copy.
prebuilt=""
if [ -n "${GATE_PREBUILT_COMPILER:-}" ]; then
  [ -x "$GATE_PREBUILT_COMPILER" ] || { echo "RED GATE_PREBUILT_COMPILER=$GATE_PREBUILT_COMPILER isn't an executable"; exit 1; }
  # chmod: the fan-out cache is on a shared mount that keeps no mode bits, so a plain copy was not executable (2026-12-07).
  cp "$GATE_PREBUILT_COMPILER" "$out/native-compiler" && chmod +x "$out/native-compiler" && echo 0 >"$out/gate_selfhost1.rc" && prebuilt=1
fi
pids=""
tag() { printf '%s' "$1" | tr '@/' '__'; } # a suite name as a file name: `cases@1/4` is `cases_1_4`
start() { # start SUITE: in the background, under the 4800 second alarm
  s=$1; t=$(tag "$s"); d="$base/g-$t"; rm -rf "$d"; mkdir -p "$d"
  printf '%s' "$s" >"$out/gate_$t.name"
  (
    t0=$(date +%s)
    if [ "$s" = selfhost1 ]; then
      TMPDIR="$d" perl -e 'alarm 4800; exec @ARGV' ./ail build compiler/main.ail -o "$out/native-compiler" >"$out/gate_$t.log" 2>&1
    else
      case "$s" in nativex*) [ "$(cat "$out/gate_selfhost1.rc" 2>/dev/null)" = 0 ] || unset NATIVE_COMPILER ;; esac # no stage 1: nativex builds its own
      TMPDIR="$d" perl -e 'alarm 4800; exec @ARGV' ./ail run tools/gate/gate.ail "$s" >"$out/gate_$t.log" 2>&1
    fi
    echo $? >"$out/gate_$t.rc"
    echo "$(($(date +%s) - t0)) $s" >>"$out/times.unsorted"
    rm -rf "$d"
  ) &
  pids="$pids $!"
}
pool() { # pool WIDTH SUITE...
  width=$1; shift; limit=1; pids=""; started_one=0
  while [ $# -gt 0 ] || [ -n "$pids" ]; do
    live=""; n=0
    for p in $pids; do
      if kill -0 "$p" 2>/dev/null; then live="$live $p"; n=$((n+1)); else started_one=1; fi
    done
    pids=$live
    # After the first suite ends: the fixed width, or the dynamic one. A hold stops NEW starts only; no job is ever killed.
    if [ "$started_one" = 1 ]; then
      if [ "$dynamic" = 1 ] && [ "$width" -gt 1 ]; then
        # A hold keeps the running jobs' count, but never below one: with nothing running, a hold of 0 would start
        # nothing again and spin (gate-width.sh: one worker always runs; a livelock seen 2026-12-07 at load 8).
        if gate_hold; then limit=$n; [ "$limit" -lt 1 ] && limit=1; hold_ticks=$((hold_ticks+1)); else limit=$(gate_width "$width"); fi
      else limit=$width; fi
      [ "$n" -gt "$maxw" ] && maxw=$n
    fi
    while [ $# -gt 0 ] && [ "$n" -lt "$limit" ]; do
      # A nativex shard waits for stage 1 (selfhost1) to finish, pass or fail; the other suites go on filling the pool.
      case "$1" in nativex*) if [ -n "$sel" ] && [ -f "$out/gate_selfhost1.name" ] && [ ! -f "$out/gate_selfhost1.rc" ]; then break; fi ;; esac
      start "$1"; shift; n=$((n+1))
    done
    # Sleep on every tick that still waits (running jobs, or a nativex shard waiting for selfhost1): a tick that only
    # polls would spin a core.
    [ -z "$pids" ] && [ $# -eq 0 ] || sleep 1
  done
  wait
}
fullrun=0; case $mode in full | final) fullrun=1 ;; esac
# GATE_SKIP_HOSTFREE=1: leave out the suites of hostfree.txt (see there); the verdict line says so.
skipped=""
if [ "${GATE_SKIP_HOSTFREE:-}" = 1 ]; then
  kept=""
  for s in $native_suites; do
    if grep -qx "$s" tools/gate/hostfree.txt; then skipped="$skipped $s"; else kept="$kept $s"; fi
  done
  native_suites=${kept# }
  [ -z "$skipped" ] || echo "SKIPPED host-free suites (the Mac gate must have been green on this head):$skipped"
fi
# selfhost1 goes in right after the first (lone) suite, so it overlaps the long suites; the nativex shards need it, and wait for it.
# nativex is sharded into the pool (`nativex@K/N`, one process each): its parts ran serially while three cores idled.
# A list that names selfhost1 itself (`--changed`: changed-suites.sh prints it last) still gets the wait: it is taken out
# of the list and goes in as `sel`, so nativex never runs next to the build that rewrites its NATIVE_COMPILER (and adds a
# second 6-9 GB compiler build beside the shards' `ail run compiler`; a cloud OOM on 2026-12-12).
sel=""
for s in $native_suites; do case "$s" in nativex*) sel=selfhost1 ;; esac; done
if [ -n "$sel" ]; then
  kept=""; for s in $native_suites; do [ "$s" = selfhost1 ] || kept="$kept $s"; done; native_suites=${kept# }
fi
[ -z "$prebuilt" ] || sel=""
# checkfuzz times 300 generated programs under one alarm: it runs alone after the pool, so the other suites' load can't
# push it past the alarm (a red under load on 2026-11-15).
# On the Mac every suite that needs far more than GATE_MB_PER_JOB runs alone too (peaks on Linux, ADR 1658): the stage-1
# compiler build first (7 GB on a Mac with 8; beside other suites it filled the swap and then the disk), and after the
# pool `std` (2.3 GB) and `guide` (6 GB). Every other suite of the final list stays under 1 GB.
alone=" checkfuzz "; [ "$host" = Darwin ] && alone=" std guide checkfuzz "
late=""; early=""
for s in $native_suites; do case "$alone" in *" $s "*) late="$late $s" ;; *) early="$early $s" ;; esac; done
ran_alone=""
set -- $early
first=${1:-}; [ $# -gt 0 ] && shift
rest="$*"
export NATIVE_COMPILER="$out/native-compiler"
# shellcheck disable=SC2086
if [ "$host" = Darwin ] && [ -n "$sel" ]; then pool 1 $sel; sel=""; ran_alone=selfhost1; fi
# shellcheck disable=SC2086
pool "$jobs" $first $sel $rest
# shellcheck disable=SC2086
[ -z "$late" ] || pool 1 $late
: >"$out/suites.log"
shown=${GATE_SHOW:-60} # RED lines printed per red suite: all of a suite's failures in one pass, not the first 8
for s in $sel $ran_alone $native_suites; do
  t=$(tag "$s")
  cat "$out/gate_$t.log" >>"$out/suites.log" 2>/dev/null
  [ "$(cat "$out/gate_$t.rc" 2>/dev/null)" = 0 ] && continue
  fails=$((fails+1))
  if [ "$s" = selfhost1 ]; then echo "RED selfhost stage 1: ./ail build compiler/main.ail"; head -8 "$out/gate_$t.log" | cut -c1-200; continue; fi
  echo "RED $s"
  grep -E "^RED |^test .* FAILED|panicked at|differs from|^error|disagreement|Symbol not found" "$out/gate_$t.log" | head -"$shown" | cut -c1-200
done
# The shards of a suite must have run every item exactly once: all N shards reported, one shared total, and the ran counts add up.
if [ "$fullrun" = 1 ] && [ "$fails" = 0 ]; then
  # Only this run's suite logs (each has a .name): suites.log repeats their lines, and a stray older log must not count.
  logs=""
  for nf in "$out"/gate_*.name; do [ -f "$nf" ] || continue; t=${nf##*/gate_}; logs="$logs $out/gate_${t%.name}.log"; done
  # shellcheck disable=SC2086 # $logs is a list of paths without spaces ($TMPDIR has none on the gate hosts)
  bad=$(cat $logs 2>/dev/null | grep -h '^SHARD ' | awk -f tools/gate/shardcover.awk)
  if [ -n "$bad" ]; then fails=$((fails+1)); echo "RED shards do not cover their suite exactly once"; echo "$bad"; fi
fi
sort -rn "$out/times.unsorted" >"$out/times.log" 2>/dev/null; rm -f "$out/times.unsorted"
[ "$dynamic" = 1 ] && echo "# gate workers: ceiling $jobs, most at once $maxw, new starts held $hold_ticks ticks" >>"$out/times.log"
# Every native binary must start (dyld/kernel32 mix-ups once aborted all of them).
if [ "$arith_ok" = 1 ]; then
  "$out/hello" >/dev/null 2>&1 || { fails=$((fails+1)); echo "RED native binaries do not start"; }
else fails=$((fails+1)); echo "RED native build of arith.ail"; fi
[ "$fails" = 0 ] && echo "GATE GREEN${final:+ (FINAL: counts only with the full suites green on this head on Linux and Windows)}${partial:+ (PARTIAL: not a release gate)}${skipped:+ (not run:$skipped)}" || echo "GATE RED ($fails failures); logs in $out"
exit $((fails > 0))
