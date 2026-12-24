#!/usr/bin/env bash
# Views sent faster than the macOS host shows them (std.app.40): the waiting ones are skipped, the last
# view sent is the last one shown, and the host leaves within half a second when its input ends right
# after a flood. Sends no key press: a test cannot press keys on a Mac unasked. Opens a window
# briefly; run it on the Mac only.
#   tools/app-host/macos/flood-check.sh
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
"$here/run.sh" >&2 || { echo "flood: RED the host did not build"; exit 1; }
exec python3 "$here/../../../tests/ui/host_flood.py" plain "$here/build/AIL App Host.app/Contents/MacOS/AILAppHost" -ApplePersistenceIgnoreState YES
