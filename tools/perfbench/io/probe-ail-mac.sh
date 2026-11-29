#!/bin/bash
# The AIL side of the write gap (ail#1663): the same 868 MB written four ways, medians of 3, in ms.
# From the repository root: tools/perfbench/io/probe-ail-mac.sh [SIZE_MB]
set -u
cd "$(git rev-parse --show-toplevel)"
mb=${1:-868}
d=${TMPDIR:-/tmp}/ail-io-probe2.$$
mkdir -p "$d"; trap 'rm -rf "$d"' EXIT
head -c $((mb * 1048576)) /dev/urandom >"$d/big.bin"
./ail build tools/perfbench/io/rd.ail -o "$d/rd" >/dev/null || exit 1
cc -O2 -o "$d/c_rd" tools/perfbench/io/c_rd.c 2>/dev/null || exit 1
echo "$(uname -sm) $mb MB"
med() { l=$1; shift; for i in 1 2 3; do "$@" | awk '{print $2}'; done | sort -n | sed -n 2p | sed "s/^/$l: /;s/\$/ ms/"; }
med "C    write_bytes (read first)       " "$d/c_rd" write_bytes "$d/big.bin" "$d/o.bin"
med "AIL  write_bytes (read first)       " "$d/rd" write_bytes "$d/big.bin" "$d/o.bin"
med "AIL  write_bytes (file removed first)" "$d/rd" wr_unlink "$d/big.bin" "$d/o.bin"
med "AIL  write_bytes (fresh zeros)       " "$d/rd" wr_zeros x "$d/o.bin" $((mb * 1048576))
med "AIL  write_at 64 MiB pieces          " "$d/rd" wr_pieces "$d/big.bin" "$d/o.bin"
# Page faults and peak memory of the readers (macOS `time -l`, Linux GNU time): a reader that reuses its pages
# faults little; one whose pages go back to the system after each collection faults on every part.
for c in 1048576 4194304; do
  echo "reader $c, faults and peak memory:"
  if [ "$(uname)" = Darwin ]; then /usr/bin/time -l "$d/rd" reader "$d/big.bin" $c 2>&1 | grep -E "page reclaims|page faults|maximum resident"
  elif [ -x /usr/bin/time ]; then /usr/bin/time -v "$d/rd" reader "$d/big.bin" $c 2>&1 | grep -E "Minor|Maximum resident"; fi
done
