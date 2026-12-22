#!/bin/bash
# The vector-loop fixes of kksimp/ail#2846, #2733, #2720, #2750, #2731, #2602 (with #2882's), checked on Linux. From a clean
# kksimp/ail checkout:   bash tools/job-vec/job.sh SHA OUTDIR [full]
# Two worktrees under OUTDIR, nothing changed elsewhere, nothing pushed. Without `full`: compile, the new tests on x86-64
# and (with qemu-user-static) ARM64, the spec's examples, remarks and timings. `full`: then the whole Linux gate.
set -u
sha=$1; mkdir -p "$2"; out=$(cd "$2" && pwd); mode=${3:-quick}
base=e2f012db6fb72efb8f328c5539a8079931e384f7
export AIL_FIX=0 AIL_CHECK_TESTS=0
for s in $base $sha; do [ -d "$out/w-$s" ] || git worktree add -q --detach "$out/w-$s" "$s" || exit 1; done
grep -m1 'model name' /proc/cpuinfo; nproc
cd "$out/w-$base" || exit 1; ./ail help > "$out/base-build.log" 2>&1 || { tail -30 "$out/base-build.log"; exit 1; }
B="$out/w-$base/ail"; N="$out/w-$sha"; cd "$N" || exit 1
echo "== 1 check, with main's CLI"
new="compiler/mir/alias.ail compiler/mir/bce.ail compiler/mir/indexoffset.ail compiler/mir/licm.ail compiler/mir/pushes.ail compiler/mir/remarks.ail compiler/mir/vecmap.ail compiler/mir/vecwhy.ail compiler/mir/inline.ail"
tests="vmap_apart vmap_push_field vmap_index_offset vmap_eight_states trap_ivoffset_first trap_ivoffset_negative trap_ivoffset_middle trap_ivoffset_last trap_ivoffset_overflow trap_ivoffset_lanes trap_ivoffset_shrink"
"$B" check compiler/main.ail 2>&1 | head -150; [ "${PIPESTATUS[0]}" = 0 ] || { echo "STOP: the compiler does not check"; exit 1; }
for t in $tests; do "$B" check tests/native/run/$t.ail > "$out/c" 2>&1 || { echo "check FAIL $t"; head -20 "$out/c"; }; done
"$B" check tools/job-vec/bench.ail 2>&1 | head -20
for f in $new $(for t in $tests; do echo tests/native/run/$t.ail; done); do "$B" fmt --check "$f" > "$out/c" 2>&1 || { echo "fmt $f"; cp "$f" "$out/f.ail"; "$B" fmt "$out/f.ail" > /dev/null 2>&1; diff "$f" "$out/f.ail" | head -40; }; done
echo "== 2 build"; ./ail help > "$out/new-build.log" 2>&1 || { tail -40 "$out/new-build.log"; exit 1; }
echo "== 3 tests"
old="vmap_minmax vmap_offset vmap_exp vmap_f32_mixed vmap_big_body vmap_scalar vmap_int trap_bce_invoff hoist_field_list ref_lanes ref_exp"
q=$(command -v qemu-aarch64-static || command -v qemu-aarch64); [ -n "$q" ] || echo "no qemu-user: ARM64 NOT RUN"
one() { # name target runner
  ./ail build --no-cache tests/native/run/$1.ail ${2:+--target $2} -o "$out/t-$1$2" > "$out/b-$1$2" 2>&1 || { echo "FAIL $1 $2: build"; head -20 "$out/b-$1$2"; return; }
  timeout 120 $3 "$out/t-$1$2" > "$out/o-$1$2" 2> "$out/e-$1$2"; st=$?
  want=$(cat tests/native/golden/$1.status 2> /dev/null || echo 0)
  if cmp -s "$out/o-$1$2" tests/native/golden/$1.out && [ $st = "$want" ]; then echo "ok $1 $2"
  else echo "FAIL $1 $2 (status $st, want $want)"; diff "$out/o-$1$2" tests/native/golden/$1.out | head -12; head -c 400 "$out/e-$1$2"; fi
}
for t in $tests $old; do one $t "" ""; [ -n "$q" ] && one $t aarch64-linux "$q"; done
echo "== 4 traps say the same as main's (message and place)"
for t in $tests; do case $t in trap_*) "$B" build --no-cache tests/native/run/$t.ail -o "$out/m-$t" > /dev/null 2>&1; "$out/m-$t" > "$out/mo" 2> "$out/me"
  cmp -s "$out/mo" "$out/o-$t" && cmp -s "$out/me" "$out/e-$t" && echo "same $t" || { echo "DIFFERS $t"; diff "$out/me" "$out/e-$t" | head; diff "$out/mo" "$out/o-$t" | head; };; esac; done
echo "== 5 remarks: main, then this"
cp tools/job-vec/bench.ail "$out/bench.ail"; cp tests/native/run/vmap_eight_states.ail "$out/eight.ail"
for w in "$B" ./ail; do echo "-- $w"
  for fn in b2846 b2733field b2733second b2733relu b2720 b2750 b2602; do echo "$fn"; "$w" perf --explain $fn "$out/bench.ail" 2>&1 | grep -i "vectorised"; done
  for fn in col8 col8_scalar; do echo $fn; "$w" perf --explain $fn "$out/eight.ail" 2>&1 | grep -i vectorised; done
done
echo "== 6 timings (idle machine wanted): main, this, main, this"
"$B" build --no-cache "$out/bench.ail" -o "$out/bm" && ./ail build --no-cache "$out/bench.ail" -o "$out/bn" && for r in 1 2; do echo "-- main"; "$out/bm"; echo "-- this"; "$out/bn"; done
echo "== 7 spec and docs"
for s in docs spec@0/4 spec@1/4 spec@2/4 spec@3/4; do tools/gate/mac-gate.sh "$s" 2>&1 | tail -15; done
[ "$mode" = full ] || { echo "DONE quick"; exit 0; }
echo "== 8 the full Linux gate, checkfuzz included"; tools/gate/mac-gate.sh 2>&1 | tail -120; echo "DONE full"
