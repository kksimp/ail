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
  out=$(AIL_CPU_SYSFS="$1" AIL_PAR_LOG=1 "$tmp/par" 2>&1 >/dev/null | head -1)
  case "$out" in
    *"$2") ;;
    *) echo "par-cores: tree '$1' wanted '$2', got: $out"; bad=1 ;;
  esac
}
check tools/par-cores/intel ", fast cores 8"
check tools/par-cores/arm ", fast cores 4"
check tools/par-cores/flat "(conc.par.17)"
check "$tmp/none" "(conc.par.17)"
if [ $bad = 0 ]; then echo "par-cores: GREEN"; else echo "par-cores: RED"; exit 1; fi
