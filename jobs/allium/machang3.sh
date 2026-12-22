#!/bin/bash
# task_park_net at #2987's head, past the point where the Mac runs out of temporary ports (55 quick runs). Stops at the first hang.
#   git fetch origin && git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/machang3.sh > /tmp/machang3.sh && bash /tmp/machang3.sh
C=1f1e42b7e065c8a279c312bf8a2fcb2f6e6f2bf8
W=${W:-$HOME/allium-asks}; mkdir -p "$W/tmp"; export TMPDIR="$W/tmp" AIL_FIX=0; ulimit -n 4096
git fetch -q origin claude/project-thread-lz39tx-parknet || exit 1
[ -d "$W/$C" ] || git worktree add -q --detach "$W/$C" "$C"; cd "$W/$C" || exit 1
echo "$(git rev-parse --short HEAD) ports $(sysctl -n net.inet.ip.portrange.first)-$(sysctl -n net.inet.ip.portrange.last) msl $(sysctl -n net.inet.tcp.msl) ms"
for t in "threads1/task_park_net threads1/task_park_net.out 200" "run/net_idle_reads_park golden/net_idle_reads_park.out 150"; do
  set -- $t; n=$(basename $1)
  ./ail build tests/native/$1.ail -o "$W/$n" >"$W/build.log" 2>&1 || { echo "RED build $n"; tail -20 "$W/build.log"; exit 1; }
  ok=0; slow=""
  for i in $(seq $3); do
    s=$SECONDS; AIL_THREADS=8 AIL_PARK=1 "$W/$n" >"$W/got" 2>"$W/err" & p=$!
    k=0; while kill -0 $p 2>/dev/null && [ $k -lt 450 ]; do sleep 0.2; k=$((k+1)); done
    if kill -0 $p 2>/dev/null; then echo "HUNG $n run $i after $ok ok"; lsof -nP -a -p $p -iTCP | awk '{print $9,$10}' | sort | uniq -c | sort -rn | head -40; echo "TIME_WAIT $(netstat -an -p tcp | grep -c TIME_WAIT)"; sample $p 1 2>/dev/null | sed -n '/Call graph/,/Total number/p' | head -60; kill -9 $p; exit 1; fi
    wait $p; rc=$?; e=$((SECONDS-s)); [ $e -ge 3 ] && slow="$slow run $i: ${e}s;"
    if [ $rc = 0 ] && cmp -s "$W/got" tests/native/$2; then ok=$((ok+1)); else echo "RED $n run $i exit $rc: $(head -c 300 "$W/got" "$W/err")"; fi
  done
  echo "$n: ok $ok of $3; slow:$slow"
done
