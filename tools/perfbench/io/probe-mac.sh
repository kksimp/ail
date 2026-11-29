#!/bin/bash
# Splits file I/O time into its parts, C only (ail#1663). From the repository root:
#   tools/perfbench/io/probe-mac.sh [SIZE_MB]
# Prints the median of 3 runs in ms per variant, one line each. Read variants: buffer reused, malloc per
# chunk, fresh mmap per chunk (freed, kept) and reopen per chunk. Write variants: one write, chunks on one
# descriptor, reopen per chunk, one write to a file removed first.
set -u
cd "$(git rev-parse --show-toplevel)"
mb=${1:-868}
d=${TMPDIR:-/tmp}/ail-io-probe.$$
mkdir -p "$d"; trap 'rm -rf "$d"' EXIT
head -c $((mb * 1048576)) /dev/urandom >"$d/big.bin"
cc -O2 -o "$d/probe" tools/perfbench/io/probe.c || exit 1
echo "$(uname -sm) $mb MB warm"
for ch in 65536 1048576 4194304; do
  for m in rd_reuse rd_malloc rd_mmap rd_keep rd_open; do
    for i in 1 2 3; do CH=$ch "$d/probe" $m "$d/big.bin" | awk '{print $2}'; done | sort -n | sed -n 2p | sed "s/^/read  $m chunk $ch: /;s/\$/ ms/"
  done
done
for m in wr_one wr_unlink wr_chunks wr_reopen; do
  for i in 1 2 3; do CH=1048576 "$d/probe" $m "$d/big.bin" "$d/o.bin" | awk '{print $2}'; done | sort -n | sed -n 2p | sed "s/^/write $m chunk 1048576: /;s/\$/ ms/"
done
