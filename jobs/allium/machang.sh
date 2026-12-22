#!/bin/bash
# Finds what task_park_net waits for when it hangs on macOS (1 of 15 runs did). BASE is before #2924, FIX is main plus the
# marker fix (#2983). For each hang it saves the stacks, the sockets and the listen counters, then stops that one run.
#   git fetch origin && git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/machang.sh > /tmp/machang.sh && bash /tmp/machang.sh
BASE=a46513d1061a18797a5b1404ff7d9bffd864576b
FIX=d02a87dc987ac259f295f51f06c2266262abb0dc
N=${N:-150}; W=${W:-$HOME/allium-asks}; mkdir -p "$W/tmp"; export TMPDIR="$W/tmp"
git fetch -q origin main claude/project-thread-lz39tx-markfind || exit 1
R=$(pwd)
echo "$(uname -sm) $(sysctl kern.ipc.somaxconn net.inet.tcp.syncookie 2>/dev/null | tr '\n' ' ')"
socks() { if command -v lsof >/dev/null; then lsof -nP -a -p "$1" -iTCP | awk '{print $NF}' | sort | uniq -c; fi; netstat -an -p tcp 2>/dev/null | grep "$2" | awk '{print $6}' | sort | uniq -c; }
for b in base fix; do
  c=$BASE; [ $b = fix ] && c=$FIX
  cd "$R" || exit 1; [ -d "$W/$c" ] || git worktree add -q --detach "$W/$c" "$c"; cd "$W/$c" || exit 1
  ./ail build tests/native/threads1/task_park_net.ail -o "$W/pn-$b" >"$W/build.log" 2>&1 || { echo "RED build $b"; tail -20 "$W/build.log"; exit 1; }
  ok=0; hung=0; bad=0
  for i in $(seq "$N"); do
    AIL_THREADS=8 AIL_PARK=1 "$W/pn-$b" >"$W/got" 2>"$W/err" & p=$!
    t=0; while kill -0 $p 2>/dev/null && [ $t -lt 150 ]; do sleep 0.2; t=$((t+1)); done
    if kill -0 $p 2>/dev/null; then
      hung=$((hung+1)); echo "HUNG $b run $i"
      if [ $hung -le 2 ]; then
        port=$(lsof -nP -a -p $p -iTCP -sTCP:LISTEN 2>/dev/null | awk 'NR==2{print $9}' | sed 's/.*://')
        echo "port $port"; socks $p "[.:]$port "; netstat -s -p tcp 2>/dev/null | grep -i "listen\|syn" 
        sample $p 2 -file "$W/hang-$b-$i.txt" >/dev/null 2>&1; sed -n '/Call graph/,/Binary Images/p' "$W/hang-$b-$i.txt" 2>/dev/null | head -150
      fi
      kill -9 $p; wait $p 2>/dev/null; [ $hung -ge 4 ] && break
    else
      wait $p; rc=$?; if [ $rc = 0 ] && cmp -s "$W/got" tests/native/threads1/task_park_net.out; then ok=$((ok+1)); else bad=$((bad+1)); echo "RED $b run $i exit $rc: $(head -c 300 "$W/got" "$W/err")"; fi
    fi
  done
  echo "$b $(git rev-parse --short HEAD): ok $ok hung $hung wrong $bad"
done
