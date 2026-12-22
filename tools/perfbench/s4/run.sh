#!/bin/sh
# S4 ceiling test for x86-64 Linux (not for merging). Run from anywhere:
#   sh tools/perfbench/s4/run.sh
# Builds lzr with this tree's compiler, patches find's inner loop (9 -> 6 instructions, base+index
# addressing) into copies with 0/4/8/12 NOP bytes before the loop head, builds the C twin with gcc,
# and prints median and min user seconds over 9 interleaved runs, 1 thread. Needs gcc, binutils, python3.
set -eu
root=$(cd "$(dirname "$0")/../../.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/s4.XXXXXX")
cd "$root"
echo "tree $(git rev-parse --short HEAD)"
./ail build tools/perfbench/big/lzr.ail -o "$work/lzr"
gcc -O2 -o "$work/lzr_gcc" tools/perfbench/big/lzr.c
python3 -I tools/perfbench/s4/patch.py "$work"
uname -srm
grep -m1 'model name' /proc/cpuinfo
uptime
python3 -I tools/perfbench/s4/bench.py "$work" 9 lzr lzr_p0 lzr_p4 lzr_p8 lzr_p12 lzr_gcc
uptime
rm -rf "$work"
