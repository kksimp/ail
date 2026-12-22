#!/bin/bash
# Allium asks: timings and host checks, macOS and Linux. All four changes together (ALL) against main plus the select fix (BASE;
# plain main never finishes the wait benchmark).
#   git fetch origin && git show origin/claude/project-thread-lz39tx-jobs:jobs/allium/unix.sh > /tmp/allium.sh && bash /tmp/allium.sh
BASE=a46513d1061a18797a5b1404ff7d9bffd864576b
ALL=86d1dda728fcc72950b34a99b95318e77c9f8e47
W=${W:-$HOME/allium-asks}; mkdir -p "$W/tmp"; export TMPDIR="$W/tmp"
P=claude/project-thread-lz39tx
git fetch -q origin main $P-selspin $P-all $P-jobs || exit 1
for f in aes_plain aes_ready; do git show "origin/$P-jobs:jobs/allium/$f.ail" > "$W/$f.ail" || exit 1; done
lim() { perl -e 'alarm shift; exec @ARGV' "$@"; }
tree() { [ -d "$W/$1" ] || git worktree add -q --detach "$W/$1" "$1"; cd "$W/$1" || exit 1; echo "=== $2 $(git rev-parse --short HEAD) $(uname -sm)"; ./ail help >/dev/null 2>"$W/build.log" || { echo "RED compiler build"; tail -30 "$W/build.log"; exit 1; }; }
build() { ./ail build "$1" -o "$2" >"$W/build.log" 2>&1 || { echo "RED build $1"; tail -20 "$W/build.log"; return 1; }; }
rep() { local bad=0 i rc; for i in $(seq "$4"); do lim 60 "$2" >"$W/got" 2>"$W/err"; rc=$?; if [ $rc != 0 ] || ! cmp -s "$W/got" "$3"; then bad=$((bad+1)); [ $bad = 1 ] && { echo "RED $1 run $i exit $rc"; head -5 "$W/got" "$W/err"; }; fi; [ $bad -ge 3 ] && break; done; echo "$1: $bad of $4 failed"; }
tree $BASE base
git show $ALL:tools/native-net/park/chan.ail > "$W/chan.ail"; build "$W/chan.ail" "$W/chan-base"; build "$W/aes_plain.ail" "$W/aes-base"
tree $ALL all
build "$W/chan.ail" "$W/chan-all"; for k in plain ready; do build "$W/aes_$k.ail" "$W/aes-$k"; done
for n in task_park task_park_queue task_park_net; do build tests/native/threads1/$n.ail "$W/$n" && for t in 1 2 4 8; do AIL_THREADS=$t AIL_PARK=1 rep "$n T=$t" "$W/$n" tests/native/threads1/$n.out 15; done; done
for n in park_word_wake chan_wake_one chan_pool_cap chan_select select_one_closed net_h2_mux park_child_pipe crypto_aead_key crypto_quic; do build tests/native/run/$n.ail "$W/$n" && for t in 1 2 8; do AIL_THREADS=$t rep "$n T=$t" "$W/$n" tests/native/golden/$n.out 10; done; done
for r in 1 2 3 4 5; do for b in base all; do echo "chan $b: $(AIL_THREADS=2 lim 60 "$W/chan-$b" 64 32 2000 16)"; done; done
for b in base plain ready; do echo "aes $b: $("$W/aes-$b" | tr '\n' ' ')"; done
