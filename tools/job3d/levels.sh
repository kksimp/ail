#!/usr/bin/env bash
# Times the quality levels of std.gfx3d on this machine, 5 to 15 minutes, with
# nothing on the screen. From the repository root:
#   tools/job3d/levels.sh [WIDTH HEIGHT]
# 1920 by 1080 unless said. Close games and videos first, and plug a laptop in.
# Ends with the folder to send: a text file and a picture of each level.
set -euo pipefail
cd "$(dirname "$0")/../.."
out="${AIL_LEVELS_OUT:-${TMPDIR:-/tmp}/ail-levels-${1:-1920}x${2:-1080}}"
mkdir -p "$out"
./ail build tools/job3d/levels.ail -o "$out/levels"
"$out/levels" "${1:-1920}" "${2:-1080}" "$out"
rm -f "$out/levels"
echo "Send this folder: $out"
