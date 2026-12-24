#!/usr/bin/env bash
# For a Windows machine with no C compiler: builds the FFI ABI check for it here, with mingw.
#   tools/ffi-abi/package-win.sh DIR
# DIR gets the C library, the two AIL programs built by this checkout for Windows and run.ps1, which runs them:
#   powershell -ExecutionPolicy Bypass -File run.ps1
# To have the Windows gate run the check with its own compiler instead, copy DIR/ailabi.dll to
# tools/ffi-abi/prebuilt/ailabi.dll on that machine (again whenever abi.c changes).
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -eq 1 ] || { echo "usage: tools/ffi-abi/package-win.sh DIR"; exit 2; }
cc=$(command -v x86_64-w64-mingw32-gcc) || { echo "package-win: no x86_64-w64-mingw32-gcc"; exit 1; }
mkdir -p "$1"
"$cc" -O2 -shared -static tools/ffi-abi/abi.c -o "$1/ailabi.dll"
./ail build tools/ffi-abi/abi.ail --target x86_64-windows -o "$1/abi.exe"
./ail build tools/ffi-abi/alloc.ail --target x86_64-windows -o "$1/alloc.exe"
cp tools/ffi-abi/abi.out "$1/abi.out"
cp tools/ffi-abi/run-packaged.ps1 "$1/run.ps1"
echo "package-win: $1 (run: powershell -ExecutionPolicy Bypass -File run.ps1)"
