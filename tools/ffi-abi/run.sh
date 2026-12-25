#!/usr/bin/env bash
# The FFI ABI check (ADR 1074): builds abi.c as a shared library with the host's
# C compiler, builds abi.ail natively with this checkout's compiler, runs it and
# compares with abi.out. Every struct class of System V x86-64, AAPCS64 (Linux
# and Apple) and Win64 passes both ways, and C calls AIL callbacks, one of which
# allocates enough for the collector to run while C is on the stack. threads.ail calls C from several
# threads at once (ADR 1787).
# Run from anywhere on macOS or Linux: tools/ffi-abi/run.sh (Windows: run.ps1).
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc=$(command -v cc || command -v clang || command -v gcc) || { echo "ffi-abi: no C compiler"; exit 1; }
case "$(uname -s)" in
  Darwin) lib=libailabi.dylib; "$cc" -O2 -dynamiclib tools/ffi-abi/abi.c -o "$tmp/$lib" ;;
  *) lib=libailabi.so; "$cc" -O2 -shared -fPIC tools/ffi-abi/abi.c -o "$tmp/$lib" ;;
esac
./ail build tools/ffi-abi/abi.ail -o "$tmp/abi"
if ! LD_LIBRARY_PATH="$tmp" DYLD_LIBRARY_PATH="$tmp" "$tmp/abi" > "$tmp/out" 2>&1; then
  cat "$tmp/out"
  echo "ffi-abi: RED (the program failed)"
  exit 1
fi
# A call with arguments past the registers allocates nothing: alloc.ail makes 2,000,000 of them, and
# AIL_GC_STATS writes a line at every collection, so it must write none.
./ail build tools/ffi-abi/alloc.ail -o "$tmp/alloc"
got=$(LD_LIBRARY_PATH="$tmp" DYLD_LIBRARY_PATH="$tmp" AIL_GC_STATS=1 "$tmp/alloc" 2>&1 || true)
if [ "$got" != 2001297000000 ]; then
  printf '%s\n' "$got" | tail -5
  echo "ffi-abi: RED (alloc.ail collected, or gave a wrong sum)"
  exit 1
fi
# C functions from several threads at once (ffi.load.4): first calls that meet, per-thread state, the
# allocator. A fault here shows in some runs only, so it runs five times.
./ail build tools/ffi-abi/threads.ail -o "$tmp/threads"
for _ in 1 2 3 4 5; do
  got=$(LD_LIBRARY_PATH="$tmp" DYLD_LIBRARY_PATH="$tmp" "$tmp/threads" 2>&1) && rc=0 || rc=$?
  if [ "$rc" != 0 ] || [ "$got" != "$(cat tools/ffi-abi/threads.out)" ]; then
    printf '%s\n' "$got" | tail -5
    echo "ffi-abi: RED (threads.ail: exit $rc)"
    exit 1
  fi
done
if diff tools/ffi-abi/abi.out "$tmp/out"; then
  echo "ffi-abi: GREEN"
else
  echo "ffi-abi: RED"
  exit 1
fi
