#!/bin/bash
# Allium asks (#2560, #2643, Windows parking): checks and timings for three branches. Linux and macOS.
#   git fetch origin && git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/unix.sh > /tmp/allium.sh && bash /tmp/allium.sh quick|suites
# quick: format, check, the new tests, repeats and timings (all hosts). suites: the gate suites (Linux only).
M=e2f012db6fb72efb8f328c5539a8079931e384f7
A=cd95a6e5a9c75f1a49ea2935bbae75328e6a8ac4
B=571f066bee4597c22285951ce5d161717639887e
C=d7ee24ed44b7bf5a41444df801a5e7fed5241541
mode=${1:-quick}
W=${W:-$HOME/allium-asks}; mkdir -p "$W/tmp"; export TMPDIR="$W/tmp"
J=claude/project-thread-lz39tx-jobs
git fetch -q origin main claude/project-thread-lz39tx claude/project-thread-lz39tx-aes claude/project-thread-lz39tx-winpark $J || exit 1
for f in aes_plain aes_ready; do git show "origin/$J:jobs/allium/$f.ail" > "$W/$f.ail" || exit 1; done
to=$(command -v timeout || command -v gtimeout || true)
lim() { local s=$1; shift; if [ -n "$to" ]; then "$to" "$s" "$@"; else perl -e 'alarm shift; exec @ARGV' "$s" "$@"; fi; }
tree() { [ -d "$W/$1" ] || git worktree add -q --detach "$W/$1" "$1"; cd "$W/$1" || exit 1; echo "=== $2 $(git rev-parse --short HEAD) $(uname -sm)"; ./ail help >/dev/null 2>"$W/build.log" || { echo "RED compiler build"; tail -30 "$W/build.log"; return 1; }; }
build() { ./ail build "$1" -o "$2" >"$W/build.log" 2>&1 || { echo "RED build $1"; tail -20 "$W/build.log"; return 1; }; }
# repeat NAME BIN OUT COUNT: count of runs whose output or exit differs (124 or 142: a hang).
rep() { local bad=0 i rc; for i in $(seq "$4"); do lim 60 "$2" >"$W/got" 2>"$W/err"; rc=$?; if [ $rc != 0 ] || ! cmp -s "$W/got" "$3"; then bad=$((bad+1)); [ $bad = 1 ] && { echo "RED $1 run $i exit $rc"; head -5 "$W/got" "$W/err"; }; fi; done; echo "$1: $bad of $4 failed"; }
fmtall() { ./ail fmt --check $(git diff --name-only --diff-filter=AM origin/main...HEAD | grep '\.ail$') 2>&1 | head -80; tools/gate/ready-check.sh; ./ail check compiler 2>&1 | tail -20; }
if [ "$mode" = quick ]; then
  tree $M main && { build "$W/aes_plain.ail" "$W/aes-main" && "$W/aes-main"; git show $A:tools/native-net/park/chan.ail > "$W/chan.ail"; build "$W/chan.ail" "$W/chan-main"; }
  tree $A "A channel waits" && { fmtall
    build tools/native-net/park/chan.ail "$W/chan-new"
    for n in task_park task_park_queue task_park_net; do build tests/native/threads1/$n.ail "$W/$n" || continue
      for t in 1 2 4 8; do for p in 1 0; do [ $n$p = task_park_net0 ] && continue; AIL_THREADS=$t AIL_PARK=$p rep "$n T=$t PARK=$p" "$W/$n" tests/native/threads1/$n.out 25; done; done; done
    for n in park_word_wake chan_wake_one chan_pool_cap chan_select net_h2_mux; do build tests/native/run/$n.ail "$W/$n" || continue
      o=tests/native/golden/$n.out; [ -f $o ] || o=tests/native/run/$n.out
      for t in 1 2 4 8; do for p in 1 0; do AIL_THREADS=$t AIL_PARK=$p rep "$n T=$t PARK=$p" "$W/$n" $o 25; done; done; done
    for r in 1 2 3; do for b in main new; do echo "chan $b run $r"; AIL_THREADS=2 lim 300 "$W/chan-$b"; done; done; }
  tree $B "B aead_key" && { fmtall
    for n in crypto_aead_key crypto_quic; do build tests/native/run/$n.ail "$W/$n" && rep $n "$W/$n" tests/native/golden/$n.out 3; done
    ./ail run tests/cases/std_crypto_aead_key_suite.ail; echo "want trap: $(cat tests/cases/std_crypto_aead_key_suite.trap)"
    for k in plain ready; do build "$W/aes_$k.ail" "$W/aes-$k" && { echo "new, $k key"; "$W/aes-$k"; }; done; }
  tree $C "C Windows parking" && { fmtall; build tests/native/run/park_child_pipe.ail "$W/pcp" && for t in 1 4; do for p in 1 0; do AIL_THREADS=$t AIL_PARK=$p rep "park_child_pipe T=$t PARK=$p" "$W/pcp" tests/native/golden/park_child_pipe.out 25; done; done; }
else
  tree $A "A suites" && tools/gate/mac-gate.sh docs fmt cases@0/4 cases@1/4 cases@2/4 cases@3/4 nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4 net sched std par_cores stress
  tree $B "B suites" && tools/gate/mac-gate.sh docs fmt crypto std cases@0/4 cases@1/4 cases@2/4 cases@3/4 nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4
  tree $C "C suites" && tools/gate/mac-gate.sh docs fmt net sched nativex@0/4 nativex@1/4 nativex@2/4 nativex@3/4
fi
