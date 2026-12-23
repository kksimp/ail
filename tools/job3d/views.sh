#!/usr/bin/env bash
# std.gfx3d.35 to .37 on Linux, under Xvfb: the memory of the program and the host
# across 60 resizes, the window's size, and the child window before and after
# `close`. Screenshots of the denser view: /tmp/gfx3d_views_{shared,copy}.png.
# From the repository root: tools/job3d/views.sh
set -uo pipefail
cd "$(dirname "$0")/../.."
command -v Xvfb >/dev/null && command -v xdotool >/dev/null && command -v xwininfo >/dev/null ||
    { echo "needs xvfb, xdotool, x11-utils and libgtk-3-dev"; exit 1; }
tools/app-host/linux/run.sh >/dev/null || exit 1
./ail build tools/job3d/views.ail -o /tmp/gfx3d_views || exit 1
Xvfb :98 -screen 0 1400x1000x24 >/dev/null 2>&1 &
screen=$!
export DISPLAY=:98
sleep 2
fail=0
host="$PWD/tools/app-host/linux/build/ail-app-host"
rss() { ps -o rss= -p "$1" 2>/dev/null | tr -d ' '; }
window() { xdotool search --name "AIL views" getwindowgeometry 2>/dev/null | awk '/Geometry/{print $2; exit}'; }
children() { xwininfo -root -tree | grep -cE '\(has no name\).* (400x300|640x480)\+'; }
for route in shared copy; do
    echo "route $route"
    AIL_APP_HOST="$host" AIL_3D_PRESENT=$route /tmp/gfx3d_views > /tmp/gfx3d_views.out 2>&1 &
    pid=$!
    for step in warm resized dense reopening closed; do
        for _ in $(seq 1 600); do grep -q "step $step:" /tmp/gfx3d_views.out && break; sleep 0.1; done
        program=$(pgrep -n -f '^/tmp/gfx3d_views')
        shown=$(pgrep -n -f "^$host")
        grep "step $step:" /tmp/gfx3d_views.out || { echo "FAILED: no step $step"; fail=1; break; }
        echo "  window $(window), program $(rss "$program") KB, host $(rss "$shown") KB, 3D child windows $(children)"
        # 50 resizes must not add memory mappings or descriptors.
        maps=$(wc -l < "/proc/$program/maps")
        fds=$(ls "/proc/$program/fd" | wc -l)
        echo "  program mappings $maps, descriptors $fds"
        if [ "$step" = warm ]; then maps_warm=$maps; fds_warm=$fds; fi
        if [ "$step" = resized ] && { [ $((maps - maps_warm)) -gt 100 ] || [ $((fds - fds_warm)) -gt 5 ]; }; then
            echo "FAILED: resizing leaks ($maps_warm -> $maps mappings, $fds_warm -> $fds descriptors)"
            fail=1
        fi
        [ "$step" = dense ] && command -v import >/dev/null && import -window root "/tmp/gfx3d_views_$route.png"
    done
    cat /tmp/gfx3d_views.out | grep -v "^step " | head -10
    kill "$pid" "${program:-$pid}" "${shown:-$pid}" 2>/dev/null
    wait "$pid" 2>/dev/null
done
kill "$screen"
[ "$fail" = 0 ] && echo "VIEWS done" || echo "VIEWS FAILED"
exit "$fail"
