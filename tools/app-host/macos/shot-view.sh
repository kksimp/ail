#!/usr/bin/env bash
# Draws one `view` line (a JSON file, e.g. tests/ui/spacing_clip_view.json) in the macOS host and writes
# the window to a PNG (AIL_APP_SHOT, kksimp/ail#1752). Opens a window briefly; run it on the Mac only.
#   tools/app-host/macos/shot-view.sh VIEW.json OUT.png [WxH]      (400x240 by default)
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ $# -ge 2 ] || { echo "usage: shot-view.sh VIEW.json OUT.png [WxH]" >&2; exit 2; }
view="$1"; out="$2"; size="${3:-400x240}"
"$here/run.sh" >&2 || { echo "shot-view: the host did not build"; exit 1; }
exe="$here/build/AIL App Host.app/Contents/MacOS/AILAppHost"
rm -f "$out"
( cat "$view"; sleep 8 ) | AIL_APP_SIZE="$size" AIL_APP_SHOT="$out" AIL_APP_SHOT_EXIT=1 "$exe" -ApplePersistenceIgnoreState YES >/dev/null
[ -s "$out" ] && { echo "shot-view: wrote $out"; sips -g pixelWidth -g pixelHeight "$out" | tail -2; } || { echo "shot-view: no PNG"; exit 1; }
