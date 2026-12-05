#!/usr/bin/env bash
# Checks the window size request (std.app.35, ADR 1405) and AIL_APP_SHOT on the macOS host:
# plays one `view` line with "size":{"w":500,"h":300} and expects a PNG of 5:3; then the same
# line with AIL_APP_SIZE=700x400, which must win (7:4); then a line with no size, which must
# be at least 1000 points wide; then edge mode (std.app.25) with AIL_APP_SIZE=700x400 and with the
# app's 500x300, which must keep their height too (kksimp/ail#2229). Opens windows briefly; run it on
# the Mac only.
#   tools/app-host/macos/shot-check.sh
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
"$here/run.sh" >&2 || { echo "shot-check: RED the host did not build"; exit 1; }
exe="$here/build/AIL App Host.app/Contents/MacOS/AILAppHost"
tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
body='"title":"shot","focus":"","tree":{"kind":"Canvas","id":"c","w":0,"h":0,"ops":[{"kind":"Fill","x":0,"y":0,"w":4000,"h":4000,"color":2105376}]}}'
sized='{"v":1,"t":"view",'"$body"
sized="$(printf '%s' "$sized" | sed 's/"title"/"size":{"w":500,"h":300},"title"/')"
plain='{"v":1,"t":"view",'"$body"
edge="$(printf '%s' "$sized" | sed 's/"t":"view",/"t":"view","edge":true,/')"

shot() { # NAME LINE [ENV=VALUE...]
    local name="$1" line="$2"; shift 2
    ( printf '%s\n' "$line"; sleep 8 ) | env "$@" AIL_APP_SHOT="$tmp/$name.png" AIL_APP_SHOT_EXIT=1 "$exe" -ApplePersistenceIgnoreState YES >/dev/null 2>"$tmp/$name.err"
    [ -s "$tmp/$name.png" ] || { echo "shot-check: RED $name wrote no PNG: $(cat "$tmp/$name.err")"; exit 1; }
    pw="$(sips -g pixelWidth "$tmp/$name.png" | awk '/pixelWidth/ {print $2}')"
    ph="$(sips -g pixelHeight "$tmp/$name.png" | awk '/pixelHeight/ {print $2}')"
    echo "shot-check: $name ${pw}x${ph} pixels"
}
shot asked "$sized" A=1;            aw=$pw; ah=$ph
shot env "$sized" AIL_APP_SIZE=700x400; ew=$pw; eh=$ph
shot none "$plain" A=1;             nw=$pw
shot edge_env "$edge" AIL_APP_SIZE=700x400; xw=$pw; xh=$ph
shot edge_asked "$edge" A=1;        yw=$pw; yh=$ph
[ $((aw * 3)) -eq $((ah * 5)) ] || { echo "shot-check: RED the app's size 500x300 gave ${aw}x${ah}"; exit 1; }
[ $((ew * 4)) -eq $((eh * 7)) ] || { echo "shot-check: RED AIL_APP_SIZE=700x400 gave ${ew}x${eh}"; exit 1; }
[ "$nw" -ge $((aw * 2)) ] || { echo "shot-check: RED the default window (${nw}) is not at least twice as wide as 500 points (${aw})"; exit 1; }
[ $((xw * 4)) -eq $((xh * 7)) ] || { echo "shot-check: RED edge mode with AIL_APP_SIZE=700x400 gave ${xw}x${xh}"; exit 1; }
[ $((yw * 3)) -eq $((yh * 5)) ] || { echo "shot-check: RED edge mode with the app's size 500x300 gave ${yw}x${yh}"; exit 1; }
echo "shot-check: GREEN"
