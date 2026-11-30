#!/bin/bash
# File I/O against C (ail#1663). From the repository root:  tools/perfbench/io/run.sh [SIZE_MB]
# Makes a file of SIZE_MB (default 868), builds rd.ail and c_rd.c, and prints the median of 5 runs
# per path in ms. Linux drops the page cache for cold runs when it can (root); macOS runs
# `purge` when it is allowed, else the runs are warm and the label says so.
set -u
cd "$(git rev-parse --show-toplevel)"
mb=${1:-868}
d=${TMPDIR:-/tmp}/ail-io-bench.$$
mkdir -p "$d"
trap 'rm -rf "$d"' EXIT
head -c $((mb * 1048576)) /dev/urandom >"$d/big.bin"
./ail build tools/perfbench/io/rd.ail -o "$d/rd" >/dev/null || exit 1
cc -O2 -o "$d/c_rd" tools/perfbench/io/c_rd.c || exit 1
cold=warm
drop() { :; }
if [ "$(uname)" = Linux ] && echo 3 >/proc/sys/vm/drop_caches 2>/dev/null; then
  cold=cold; drop() { sync; echo 3 >/proc/sys/vm/drop_caches; }
elif [ "$(uname)" = Darwin ] && purge 2>/dev/null; then
  cold=cold; drop() { purge; }
fi
med() { # label cmd...
  l=$1; shift
  for i in 1 2 3 4 5; do drop; "$@" | awk '{print $2}'; done | sort -n | sed -n 3p | sed "s/^/$l ($cold): /;s/$/ ms/"
}
med "C    read_bytes    " "$d/c_rd" read_bytes "$d/big.bin"
med "AIL  read_bytes    " "$d/rd" read_bytes "$d/big.bin"
for c in 65536 1048576 4194304; do
  med "C    reader $c" "$d/c_rd" reader "$d/big.bin" $c
  med "AIL  reader $c" "$d/rd" reader "$d/big.bin" $c
  med "AIL  read_into $c" "$d/rd" into "$d/big.bin" $c
done
med "C    write_bytes   " "$d/c_rd" write_bytes "$d/big.bin" "$d/o.bin"
med "AIL  write_bytes   " "$d/rd" write_bytes "$d/big.bin" "$d/o.bin"
med "AIL  Writer 1 MiB  " "$d/rd" writer "$d/big.bin" "$d/o.bin"
