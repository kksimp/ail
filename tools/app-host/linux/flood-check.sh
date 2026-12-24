#!/usr/bin/env bash
# Views sent faster than the Linux host draws them (std.app.40): a key press and closing the window
# arrive within half a second, and the last view sent is the last one drawn. Builds the host first and
# runs under xvfb-run when there is no display. Needs xdotool.
#   tools/app-host/linux/flood-check.sh
set -u
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
"$here/run.sh" >&2 || { echo "flood: RED the host did not build"; exit 1; }
if [ -z "${DISPLAY:-}" ] && [ -z "${WAYLAND_DISPLAY:-}" ]; then
    command -v xvfb-run >/dev/null 2>&1 || { echo "flood: no display and no xvfb-run (apt install xvfb)"; exit 2; }
    exec xvfb-run -a "$0" "$@"
fi
exec python3 "$here/../../../tests/ui/host_flood.py" x11 "$here/build/ail-app-host"
