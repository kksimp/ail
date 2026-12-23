#!/usr/bin/env bash
# The `vrun` instruction sequences of the early-exit vector loops (native.vec.15, ADR 1716) against a scalar
# count, with the elements ending at the end of a page: tools/native-vexit/run.sh [x64|a64|all]
# Needs a C compiler (ADR 0010 allows one in tests). x64 runs on an x86-64 host; a64 runs on an ARM64 host,
# or on Linux x86-64 with aarch64-linux-gnu-gcc and qemu-aarch64 (-static). A half that can't run here is skipped
# with a message. Prints `VEXIT GREEN (N checks)` per half that ran,
# `VEXIT GREEN (loops)` when every function of tests/native/run/vexit_stops.ail got its vector loop, or `VEXIT RED`.
set -u
cd "$(dirname "$0")/../.."
here=tools/native-vexit
want="${1:-all}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
host="$(uname -m)"
status=0

# The encoder files each sequence needs (the same set tools/gate/asm.ail copies, with asm_vexit.ail).
files_x64="asm.ail asm_lane.ail asm_evex.ail asm_vexit.ail"
files_a64="asm.ail asm_lane.ail asm_lane_b.ail asm_vexit.ail"

emit() { # arch
  mkdir -p "$work/$1/$1/asm"
  local list="files_$1"
  for f in ${!list}; do cp "compiler/$1/$f" "$work/$1/$1/asm/"; done
  cp "$here/emit_$1.ail" "$work/$1/main.ail"
  ./ail run "$work/$1/main.ail" > "$work/$1.S" || { echo "VEXIT RED: emit_$1.ail failed"; return 1; }
  printf '#if defined(__ELF__)\n.section .note.GNU-stack,"",%%progbits\n#endif\n' >> "$work/$1.S"
}

if [ "$want" = all ] || [ "$want" = x64 ]; then
  if [ "$host" = x86_64 ] || [ "$host" = amd64 ]; then
    emit x64 && cc -O1 -o "$work/x64.bin" "$here/check.c" "$work/x64.S" && "$work/x64.bin" || status=1
  else
    echo "native-vexit: x64 skipped (host is $host)"
  fi
fi
if [ "$want" = all ] || [ "$want" = a64 ]; then
  if [ "$host" = arm64 ] || [ "$host" = aarch64 ]; then
    emit a64 && cc -O1 -o "$work/a64.bin" "$here/check.c" "$work/a64.S" && "$work/a64.bin" || status=1
  elif command -v aarch64-linux-gnu-gcc >/dev/null 2>&1 && command -v qemu-aarch64-static >/dev/null 2>&1; then
    emit a64 && aarch64-linux-gnu-gcc -O1 -static -o "$work/a64.bin" "$here/check.c" "$work/a64.S" \
      && qemu-aarch64-static "$work/a64.bin" || status=1
  else
    echo "native-vexit: a64 skipped (no aarch64-linux-gnu-gcc and qemu-aarch64-static)"
  fi
fi

# Every search and compare function of the stopping-position test (all but its helpers) gets a vector loop: a change that stops the
# pass from matching would leave that test green and scalar.
if [ "$want" = all ]; then
  [ -x .native/ail ] || ./ail check tests/native/run/vexit_stops.ail > /dev/null 2>&1
  missing="$(.native/ail mir tests/native/run/vexit_stops.ail 2>/dev/null | awk '
    /^fn /{ if (name != "" && !hit) print name; name = $2; sub(/\(.*/, "", name); hit = 0; if (name ~ /^(main|sizes|stops|report)$/) name = "" }
    /prim vrun\(/{ hit = 1 }
    END{ if (name != "" && !hit) print name; if (NR == 0) print "(no MIR printed)" }')"
  if [ -n "$missing" ]; then
    echo "VEXIT RED: no vector loop in:" $missing
    status=1
  else
    echo "VEXIT GREEN (loops)"
  fi
fi
exit $status
