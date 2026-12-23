#!/usr/bin/env bash
# The fast-core reading on Linux (conc.par.26): builds par.ail and runs it with AIL_CPU_SYSFS pointing at
# made-up sysfs trees. AIL_PAR_LOG then says how many fast cores the runtime read: 8 for an Intel tree with
# 8 performance and 8 efficiency CPUs, 4 for an Arm tree of four 1024 and four 400 capacities, none for an
# equal-core tree, an empty one or a missing one. The pool itself stays whole off macOS.
# Run from anywhere: tools/par-cores/run.sh (macOS reads sysctl, so it is skipped there).
set -euo pipefail
cd "$(dirname "$0")/../.."
if [ "$(uname -s)" != Linux ]; then echo "par-cores: SKIPPED"; exit 0; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
./ail build tools/par-cores/par.ail -o "$tmp/par"
bad=0
check() { # tree expected-suffix
  out=$(AIL_CPU_SYSFS="$1" AIL_PAR_LOG=1 "$tmp/par" 2>&1 >/dev/null)
  out=${out%%$'\n'*}
  case "$out" in
    *"$2") ;;
    *) echo "par-cores: tree '$1' wanted '$2', got: $out"; bad=1 ;;
  esac
}
check tools/par-cores/intel ", fast cores 8"
check tools/par-cores/arm ", fast cores 4"
check tools/par-cores/flat "(conc.par.17)"
check "$tmp/none" "(conc.par.17)"
# Wide regions (conc.par.27): a 2 + 2 tree with AIL_PAR_WIDE=1 narrows the pool to 2 and a big region
# goes wide (4 workers); the result is the one of one thread.
./ail build tools/par-cores/probes/compute.ail -o "$tmp/compute"
want=$(AIL_THREADS=1 "$tmp/compute")
got=$(AIL_CPU_SYSFS=tools/par-cores/hybrid22 AIL_PAR_WIDE=1 AIL_PAR_LOG=1 "$tmp/compute" 2>"$tmp/wide.log")
if [ "$got" != "$want" ]; then echo "par-cores: wide result '$got' wanted '$want'"; bad=1; fi
if [ "$(nproc)" -ge 4 ] && ! grep -q "4 of 2 workers" "$tmp/wide.log"; then echo "par-cores: no wide region: $(head -2 "$tmp/wide.log")"; bad=1; fi
# The spare pool (conc.par.28): with the 2 + 2 tree the spare pool is the 2 slow CPUs (2-3), a spare task's
# thread is bound to them, and the results are those of the default pool; one spare worker still runs a task
# that waits for a task of its own.
./ail build tools/par-cores/probes/spare.ail -o "$tmp/spare"
sp=$(AIL_CPU_SYSFS=tools/par-cores/hybrid22 "$tmp/spare")
case "$sp" in
  *"spare 2"*"loop true"*"nested true"*"default true"*) ;;
  *) echo "par-cores: spare pool wanted spare 2 and true results, got: $sp"; bad=1 ;;
esac
if [ "$(nproc)" -ge 4 ]; then
  case "$sp" in *"2-3") ;; *) echo "par-cores: a spare task was not bound to CPUs 2-3: $sp"; bad=1 ;; esac
fi
sp1=$(AIL_SPARE_THREADS=1 timeout 60 "$tmp/spare") || { echo "par-cores: spare pool of one stalled"; bad=1; }
case "$sp1" in *"spare 1"*"nested true"*) ;; *) echo "par-cores: spare 1 got: $sp1"; bad=1 ;; esac
# Physical cores (conc.par.28): the smt tree has CPUs 0-3 on 2 cores of 2 threads; a tree with no topology
# gives the logical cores.
./ail build tools/par-cores/probes/physical.ail -o "$tmp/physical"
lg=$(nproc)
ph=$(AIL_CPU_SYSFS=tools/par-cores/smt "$tmp/physical")
# Only CPUs 0-3 are in the tree: on another count a CPU has no files and the answer is the logical cores.
if [ "$lg" = 4 ]; then want="physical 2 logical 4"; else want="physical $lg logical $lg"; fi
if [ "$lg" -ge 4 ] && [ "$ph" != "$want" ]; then echo "par-cores: smt tree wanted '$want', got: $ph"; bad=1; fi
ph0=$(AIL_CPU_SYSFS=tools/par-cores/flat "$tmp/physical")
if [ "$ph0" != "physical $lg logical $lg" ]; then echo "par-cores: flat tree wanted physical $lg, got: $ph0"; bad=1; fi
# A split loop's region (conc.par.20) is run by workers only: after a wide block, a narrow one must not wait
# for efficiency workers that take nothing (#2204). 96 runs, 16 at a time; before the fix about 2% hung.
./ail build tests/native/run/par_split_trap.ail -o "$tmp/split"
for _ in 1 2 3 4 5 6; do
  for _ in $(seq 16); do
    (rc=0; AIL_CPU_SYSFS=tools/par-cores/hybrid22 AIL_PAR_WIDE=1 timeout 30 "$tmp/split" >/dev/null 2>&1 || rc=$?; echo "$rc" >>"$tmp/split.rc") &
  done
  wait
done
hung=$(grep -c '^124$' "$tmp/split.rc" || true)
if [ "$hung" != 0 ]; then echo "par-cores: split loop hung in $hung of 96 runs"; bad=1; fi
if [ $bad = 0 ]; then echo "par-cores: GREEN"; else echo "par-cores: RED"; exit 1; fi
