#!/usr/bin/env bash
# The gate fanned out over several containers, with the compiler built once per head (ADR 1340, docs/decisions/1340-gate-fanout.md).
#
#   tools/gate/fanout.sh build [SHA]         build the head once and publish it to the cache
#   tools/gate/fanout.sh plan [N]            print the N shards (default 8): `I: SUITE...`, balanced by tools/gate/weights.txt
#   tools/gate/fanout.sh shard I [N]         in one container: restore the cache, run shard I of N, publish its result
#   tools/gate/fanout.sh merge [N]           in any container: read the N results, check they cover the gate, print the verdict
#   tools/gate/fanout.sh status [N]          which shards have published (a quick look while they run)
#
# Run from the repository root, with HEAD checked out at the chain head (`git checkout --detach SHA`). Every command
# works on `git rev-parse HEAD`; nothing is reused for another sha.
#
# The cache is $GATE_CACHE/SHA/ (default /mnt/project-files/gate-cache, the project folder every container shares):
#   manifest        commit, tree, host, seed tag, sha256 of the two artifacts, the seconds the build took, selfhost1 rc
#   native.tar      .native/ail, ail.stage and ail.src (the checksum of its sources): the CLI the seed builds from this head's sources (about 2 minutes)
#   native-compiler the stage-1 compiler of `./ail build compiler/main.ail` (the gate's `selfhost1` check, about 90 s)
#   shard-I/        one result per shard: rc, suites, verdict.txt, times.log, gate_*.log
# `shard` verifies before it reuses anything: HEAD is the cache's commit, the tree has no change under compiler/, std/ or
# tools/, the host matches, and both artifacts hash to the manifest. Any mismatch is an error, never a silent rebuild.
# `build` is idempotent: a verified cache for the sha is a hit; otherwise it always rebuilds .native/ail. Exit codes: 0 green, 1 red, 2 setup or cache error.
set -u
cd "$(git rev-parse --show-toplevel)" || exit 2
root=$(pwd)
die() { echo "fanout: $*" >&2; exit 2; }
cache_base="${GATE_CACHE:-/mnt/project-files/gate-cache}"
cache_base=${cache_base%/}
sha=$(git rev-parse HEAD) || die "not a git checkout"
dir="$cache_base/$sha"
host="$(uname -s)-$(uname -m)"
sum256() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
now() { date +%s; }
field() { sed -n "s/^$1=//p" "$dir/manifest" 2>/dev/null | head -n 1; } # field KEY: a manifest value

clean_tree() { # no tracked change that the build or the suites read
  [ -z "$(git status --porcelain --untracked-files=no -- compiler std tools tests examples docs 2>/dev/null)" ] ||
    die "the tree differs from HEAD under compiler, std, tools, tests, examples or docs: a cache is for a commit, not for edits"
}

verify_cache() { # 0 when the cache holds this commit's artifacts and they hash as the manifest says
  [ -f "$dir/manifest" ] || return 1
  [ "$(field commit)" = "$sha" ] || return 1
  [ "$(field tree)" = "$(git rev-parse 'HEAD^{tree}')" ] || return 1
  [ "$(field host)" = "$host" ] || return 1
  [ "$(field selfhost1_rc)" = 0 ] || return 1
  [ "$(sum256 "$dir/native.tar")" = "$(field native_tar_sha256)" ] || return 1
  [ "$(sum256 "$dir/native-compiler")" = "$(field native_compiler_sha256)" ] || return 1
}

cmd_build() {
  [ -z "${1:-}" ] || [ "$1" = "$sha" ] || [ "$(git rev-parse "$1" 2>/dev/null)" = "$sha" ] || die "HEAD is $sha, not $1: check the head out first"
  clean_tree
  if verify_cache; then echo "cache hit: $dir ($(field build_seconds) s of build saved per container)"; return 0; fi
  work=$(mktemp -d "${TMPDIR:-/tmp}/fanout-build.XXXXXX") || die "no scratch directory"
  trap 'rm -rf "$work"' EXIT
  t0=$(now)
  # Never publish a CLI that was here before: a `.native/ail` put in place by hand, or by `shard` for another head, passes
  # `./ail`'s staleness test when it is newer than the sources. A checksum that matches nothing makes `./ail` rebuild it.
  # The caller's environment must not skip that test or name another compiler either.
  unset AIL_NATIVE_FRESH AIL_NATIVE_COMPILER
  mkdir -p .native && echo "fanout build" >.native/ail.src || die "can't write .native"
  # Stage 0 to stage 1 CLI: the seed builds .native/ail from this head's sources; the build of arith.ail is also the
  # "native binaries start" check that mac-gate.sh makes.
  ./ail build tests/native/run/arith.ail -o "$work/hello" >"$work/build.log" 2>&1 || { cat "$work/build.log"; die "the CLI does not build from this head"; }
  "$work/hello" >/dev/null 2>&1 || die "native binaries do not start"
  # The `selfhost1` check: the native compiler builds compiler/main.ail. The gate's other suites and nativex reuse it.
  AIL_NATIVE_FRESH=1 AIL_FIX=0 TMPDIR="$work" ./ail build compiler/main.ail -o "$work/native-compiler" >"$work/selfhost1.log" 2>&1 ||
    { head -8 "$work/selfhost1.log" | cut -c1-200; echo "RED selfhost stage 1: ./ail build compiler/main.ail"; exit 1; }
  tar -C .native -cf "$work/native.tar" ail ail.stage ail.src || die "can't pack .native"
  t1=$(now)
  mkdir -p "$cache_base" || die "can't create $cache_base"
  stage="$cache_base/.build-$sha.$$"; rm -rf "$stage"; mkdir -p "$stage"
  cp "$work/native.tar" "$work/native-compiler" "$stage/" || die "can't write the cache"
  {
    echo "commit=$sha"
    echo "tree=$(git rev-parse 'HEAD^{tree}')"
    echo "host=$host"
    echo "seed_tag=$(cat .native/seed.tag 2>/dev/null)"
    echo "native_tar_sha256=$(sum256 "$stage/native.tar")"
    echo "native_compiler_sha256=$(sum256 "$stage/native-compiler")"
    echo "selfhost1_rc=0"
    echo "build_seconds=$((t1 - t0))"
    echo "built_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
  } >"$stage/manifest"
  # Publish whole or not at all: a concurrent `build` of the same head is two equal copies, and the last rename wins.
  [ ! -e "$dir" ] || mv "$dir" "$cache_base/.old-$sha.$$" || die "can't replace $dir"
  mv "$stage" "$dir" || die "can't publish $dir"; rm -rf "$cache_base/.old-$sha.$$"
  verify_cache || die "the published cache does not verify (the share may need a moment: run build again)"
  echo "built $sha in $((t1 - t0)) s; cache: $dir"
}

suite_list() { grep -v '^#' tools/gate/suites.txt | grep -v '^$'; }

cmd_plan() { # greedy longest-first: each suite to the shard with the least weight so far
  n=${1:-8}
  case "$n" in '' | *[!0-9]* | 0) die "N must be a positive number" ;; esac
  suite_list | awk -v n="$n" '
    FNR == NR { if ($0 !~ /^#/ && NF == 2) w[$2] = $1; next }
    { s[++c] = $1; ww[c] = ($1 in w) ? w[$1] : 60 }
    END {
      for (i = 1; i <= c; i++) idx[i] = i
      for (i = 1; i <= c; i++) for (j = i + 1; j <= c; j++) if (ww[idx[j]] > ww[idx[i]]) { t = idx[i]; idx[i] = idx[j]; idx[j] = t }
      for (i = 1; i <= n; i++) load[i] = 0
      for (k = 1; k <= c; k++) {
        b = 1; for (i = 2; i <= n; i++) if (load[i] < load[b]) b = i
        load[b] += ww[idx[k]]; list[b] = list[b] " " s[idx[k]]
      }
      for (i = 1; i <= n; i++) if (list[i] != "") printf "%d:%s   # about %d s\n", i - 1, list[i], load[i]
    }' tools/gate/weights.txt -
}

shard_suites() { # shard_suites I N: the suites of shard I, in plan order
  cmd_plan "$2" | awk -F: -v i="$1" '$1 == i { sub(/#.*/, "", $2); print $2 }'
}

cmd_shard() {
  i=${1:-}; n=${2:-8}
  case "$i" in '' | *[!0-9]*) die "usage: fanout.sh shard I [N]" ;; esac
  suites=$(shard_suites "$i" "$n")
  [ -n "$suites" ] || die "shard $i of $n has no suites (plan $n prints the shards)"
  # nativex leaves its ARM64 half out, and stays green, when the emulator is missing: a shard must not do that unseen.
  case "$(uname -s)-$(uname -m) $suites" in
    Linux-x86_64*nativex*)
      { command -v qemu-aarch64-static || command -v qemu-aarch64; } >/dev/null 2>&1 && [ -e /usr/aarch64-linux-gnu/lib/ld-linux-aarch64.so.1 ] ||
        die "shard $i runs nativex, whose ARM64 half needs an emulator: apt-get install -y qemu-user-static libc6-arm64-cross" ;;
  esac
  clean_tree
  verify_cache || die "no verified cache for $sha in $dir: run \`tools/gate/fanout.sh build\` first (or wait for it)"
  t0=$(now)
  mkdir -p .native && tar -C .native -xf "$dir/native.tar" || die "can't restore .native"
  touch .native/ail # newer than every source: ./ail doesn't rebuild it
  work=$(mktemp -d "${TMPDIR:-/tmp}/fanout-shard.XXXXXX") || die "no scratch directory"
  # shellcheck disable=SC2086
  GATE_PREBUILT_COMPILER="$dir/native-compiler" TMPDIR="$work" tools/gate/mac-gate.sh $suites >"$work/verdict.txt" 2>&1
  rc=$?
  t1=$(now)
  res="$dir/shard-$i"; stage="$dir/.shard-$i.$$"; rm -rf "$stage"; mkdir -p "$stage"
  cp "$work"/ail-gate/gate_*.log "$work"/ail-gate/times.log "$stage/" 2>/dev/null
  cp "$work/verdict.txt" "$stage/verdict.txt"
  printf '%s\n' "$rc" >"$stage/rc"
  printf '%s\n' $suites >"$stage/suites"
  printf '%s\n' "$((t1 - t0))" >"$stage/seconds"
  printf '%s\n' "$n" >"$stage/of"
  [ ! -e "$res" ] || mv "$res" "$dir/.old-$i.$$"
  mv "$stage" "$res"; rm -rf "$dir/.old-$i.$$"
  cat "$work/verdict.txt"
  echo "shard $i of $n: rc=$rc, $((t1 - t0)) s; result $res"
  rm -rf "$work"
  exit "$rc"
}

cmd_status() {
  n=${1:-8}
  [ -d "$dir" ] || { echo "no cache for $sha yet"; return 0; }
  echo "head $sha: build $(verify_cache && echo "cached ($(field build_seconds) s)" || echo "not cached")"
  i=0
  while [ "$i" -lt "$n" ]; do
    if [ -f "$dir/shard-$i/rc" ]; then echo "shard $i: rc=$(cat "$dir/shard-$i/rc") $(cat "$dir/shard-$i/seconds") s"; else echo "shard $i: not published"; fi
    i=$((i + 1))
  done
}

cmd_merge() {
  n=${1:-8}
  fails=0; longest=0; allsuites=""; logs=""
  verify_cache || die "no verified cache for $sha (the shards ran on another head, or none built)"
  i=0
  while [ "$i" -lt "$n" ]; do
    r="$dir/shard-$i"
    if [ ! -f "$r/rc" ]; then echo "RED shard $i of $n has not published a result"; fails=$((fails + 1)); i=$((i + 1)); continue; fi
    if [ "$(cat "$r/of")" != "$n" ]; then echo "RED shard $i was run as 1 of $(cat "$r/of"), not of $n"; fails=$((fails + 1)); i=$((i + 1)); continue; fi
    s=$(cat "$r/seconds"); [ "$s" -gt "$longest" ] && longest=$s
    # the shard must have run the suites this plan gives it, nothing else
    want=$(shard_suites "$i" "$n" | tr -s ' ' '\n' | grep -v '^$' | sort | tr '\n' ' ')
    got=$(sort "$r/suites" | tr '\n' ' ')
    if [ "$want" != "$got" ]; then echo "RED shard $i ran [$got], the plan says [$want]"; fails=$((fails + 1)); fi
    if [ "$(cat "$r/rc")" != 0 ]; then
      fails=$((fails + 1)); echo "RED shard $i (rc=$(cat "$r/rc")):"; grep -v -E '^(GATE GREEN|GATE RED)' "$r/verdict.txt" | head -60
    fi
    allsuites="$allsuites $got"
    for l in "$r"/gate_*.log; do [ -f "$l" ] && logs="$logs $l"; done
    i=$((i + 1))
  done
  # every suite of suites.txt exactly once across the shards
  expect=$(suite_list | sort | tr '\n' ' ')
  have=$(printf '%s\n' $allsuites | sort | tr '\n' ' ')
  [ "$expect" = "$have" ] || { fails=$((fails + 1)); echo "RED the shards' suites are not the gate's suites"; echo "  gate:   $expect"; echo "  shards: $have"; }
  # shellcheck disable=SC2086
  bad=$(cat $logs 2>/dev/null | grep -h '^SHARD ' | awk -f tools/gate/shardcover.awk)
  [ -z "$bad" ] || { fails=$((fails + 1)); echo "RED shards do not cover their suite exactly once"; echo "$bad"; }
  echo "build $(field build_seconds) s once; longest shard $longest s; shards $n"
  if [ "$fails" = 0 ]; then echo "GATE GREEN (fan-out, $n shards, head $sha)"; return 0; fi
  echo "GATE RED ($fails failures); results in $dir"; return 1
}

c=${1:-}; [ $# -gt 0 ] && shift
case "$c" in
  build) cmd_build "$@" ;;
  plan) cmd_plan "$@" ;;
  shard) cmd_shard "$@" ;;
  merge) cmd_merge "$@" ;;
  status) cmd_status "$@" ;;
  *) sed -n '2,10p' "$0"; exit 2 ;;
esac
