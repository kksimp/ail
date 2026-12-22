#!/bin/bash
# Is the task_park_net hang the test's burst of 300 connects? Three parts: a Python control with no AIL, the old test with
# the readers' errors printed (stops at 3 hangs), and the changed test (must pass every time).
#   git fetch origin && git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/machang2.sh > /tmp/machang2.sh && bash /tmp/machang2.sh
C=5243d86b48b708fe6e126adac2c73796c962ae56
W=${W:-$HOME/allium-asks}; mkdir -p "$W/tmp"; export TMPDIR="$W/tmp"; ulimit -n 4096
B=claude/project-thread-lz39tx
git fetch -q origin $B-parknet $B-jobs || exit 1
for f in burst.py parknet_probe.ail; do git show "origin/$B-jobs:jobs/allium/$f" > "$W/$f" || exit 1; done
echo "$(uname -sm) $(sysctl kern.ipc.somaxconn net.inet.tcp.disable_access_to_stats 2>/dev/null | tr '\n' ' ')"
python3 "$W/burst.py" 200
[ -d "$W/$C" ] || git worktree add -q --detach "$W/$C" "$C"; cd "$W/$C" || exit 1
export AIL_FIX=0
./ail build "$W/parknet_probe.ail" -o "$W/pn-old" >"$W/build.log" 2>&1 && ./ail build tests/native/threads1/task_park_net.ail -o "$W/pn-new" >>"$W/build.log" 2>&1 || { echo "RED build"; tail -20 "$W/build.log"; exit 1; }
for b in old new; do
  n=150; [ $b = new ] && n=300; ok=0; hung=0; bad=0
  for i in $(seq $n); do
    AIL_THREADS=8 AIL_PARK=1 "$W/pn-$b" >"$W/got" 2>"$W/err" & p=$!
    t=0; while kill -0 $p 2>/dev/null && [ $t -lt 170 ]; do sleep 0.2; t=$((t+1)); done
    if kill -0 $p 2>/dev/null; then hung=$((hung+1)); echo "HUNG $b run $i; reader errors:"; sed 's/after \([0-9]*\)[0-9][0-9][0-9] ms/after \1 s/' "$W/err" | sort | uniq -c | head -12; kill -9 $p; wait $p 2>/dev/null; [ $hung -ge 3 ] && break
    else wait $p; rc=$?; if [ $rc = 0 ] && cmp -s "$W/got" tests/native/threads1/task_park_net.out; then ok=$((ok+1)); else bad=$((bad+1)); echo "RED $b run $i exit $rc: $(head -c 300 "$W/got" "$W/err")"; fi; fi
  done
  echo "$b: ok $ok hung $hung wrong $bad"
done
