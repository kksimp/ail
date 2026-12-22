#!/bin/bash
# Job 1 for ail-linux (kksimp/ail#2882 diagnosis, #2884 Linux half). From any directory: bash job1-linux.sh REPO OUTDIR FIXSHA
# REPO is the ail checkout; refexp.ail must sit beside this script. Pushes nothing. About an hour, most of it part B.
set -u
repo=$(cd "$1" && pwd); mkdir -p "$2"; out=$(cd "$2" && pwd); here=$(cd "$(dirname "$0")" && pwd)
M=e2f012db6fb72efb8f328c5539a8079931e384f7     # main
P=7197243d605f0e867e6f2f9661a362f6be57635d     # the pin of #2884
cd "$repo" && git fetch -q origin
for s in $M $P; do [ -d "$out/w-$s" ] || git worktree add -q --detach "$out/w-$s" $s || exit 1; done
echo "== A: #2882 at $M"; cd "$out/w-$M"; git log -1 --format=%H; grep -m1 'model name' /proc/cpuinfo; ./ail help > /dev/null || exit 1
mkdir -p "$out/p"; cp "$here/refexp.ail" "$out/p/refexp.ail"
for off in none vmap refbce fwdhoist; do
    echo "-- AIL_OPT_OFF=$off"
    AIL_OPT_OFF=$off ./ail build --no-cache "$out/p/refexp.ail" -o "$out/refexp-$off" && "$out/refexp-$off" | tail -8
done
.native/ail mir "$out/p/refexp.ail" compiler/rt/native > "$out/refexp.mir" 2> "$out/refexp.mir.err"
awk '/^fn /{p = ($2 ~ /^v_/)} p' "$out/refexp.mir" > "$out/refexp-v.mir"; wc -l "$out/refexp-v.mir"
for f in v_ref_noexp v_ref v_comp_noexp; do echo "-- MIR $f"; awk -v f="$f" '/^fn /{split($2, a, /[(<]/); p = (a[1] == f)} p' "$out/refexp-v.mir" | head -220; done
echo "== A2: the fixes of #2882 and #2881 at $3"; [ -d "$out/w-fix" ] || git worktree add -q --detach "$out/w-fix" "$3" || exit 1
cd "$out/w-fix"; git log -1 --format=%H
for f in compiler/main.ail std/gpu/ptx.ail std/gpu/gpu.ail tools/gpu/cuda/moebench.ail; do echo "-- check $f"; ./ail check "$f" 2>&1 | tail -30; done
for t in ref_exp ref_lanes ref_lanes_trap hoist_field_list; do
    ./ail build --no-cache tests/native/run/$t.ail -o "$out/$t" 2>&1 | tail -20; "$out/$t" > "$out/$t.out" 2> "$out/$t.err"; st=$?
    want=$(cat tests/native/golden/$t.status 2> /dev/null || echo 0)
    if cmp -s "$out/$t.out" tests/native/golden/$t.out && [ $st = $want ]; then echo "ok $t"; else echo "FAIL $t (status $st)"; head -c 1500 "$out/$t.out"; head -c 500 "$out/$t.err"; fi
done
for off in none quietcall; do
    echo "-- AIL_OPT_OFF=$off"; AIL_OPT_OFF=$off ./ail build --no-cache "$out/p/refexp.ail" -o "$out/fix-$off" && "$out/fix-$off" | tail -8
done
.native/ail mir "$out/p/refexp.ail" compiler/rt/native 2> /dev/null | awk '/^fn /{split($2, a, /[(<]/); p = (a[1] == "v_ref" || a[1] == "v_comp")} p' | head -400 > "$out/fix-v.mir"; head -300 "$out/fix-v.mir"
./ail run tests/cases/std_gpu_cuda.ail; ./ail run tests/cases/std_gpu_msl.ail | diff - tests/cases/std_gpu_msl.out && echo "ok std_gpu_msl"
echo "== B: #2884 on Linux, 20 seed builds of compiler/main.ail at $P"; cd "$out/w-$P"
./ail help > /dev/null; ls -l .native/seed*; ok=0; bad=0
for i in $(seq 20); do
    if .native/seed build "$PWD/compiler/main.ail" -o "$out/s.$i" 2> "$out/s.$i.err"; then ok=$((ok + 1)); sha256sum < "$out/s.$i" | cut -c1-16 >> "$out/shas"
    else bad=$((bad + 1)); echo "run $i failed: $(head -c 400 "$out/s.$i.err")"; fi
    rm -f "$out/s.$i"
done
echo "ok $ok, failed $bad; distinct outputs:"; sort "$out/shas" | uniq -c
