#!/usr/bin/env bash
# Times the quality levels of std.gfx3d on this machine, 5 to 15 minutes, with
# nothing on the screen. From the repository root:
#   tools/job3d/levels.sh [WIDTH HEIGHT] [low | medium | high | ultra]... [quick]
# 1920 by 1080 unless said. Close games and videos first, and plug a laptop in.
# Ends with the folder to send: a text file and a picture of each level.
set -euo pipefail
cd "$(dirname "$0")/../.."
w=1920 h=1080
if [[ "${1:-}" =~ ^[0-9]+$ && "${2:-}" =~ ^[0-9]+$ ]]; then w=$1 h=$2; shift 2; fi
for word in "$@"; do
  case "$word" in low|medium|high|ultra|quick) ;; *)
    echo "levels.sh: no such word: $word. It takes WIDTH HEIGHT, then low, medium, high, ultra or quick" >&2; exit 2 ;;
  esac
done
out="${AIL_LEVELS_OUT:-${TMPDIR:-/tmp}/ail-levels-${w}x$h}"
mkdir -p "$out"
./ail build tools/job3d/levels.ail -o "$out/levels"
"$out/levels" "$w" "$h" "$@" "$out/"
rm -f "$out/levels"
echo "Send this folder: $out"
