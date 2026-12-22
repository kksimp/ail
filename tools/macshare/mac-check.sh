#!/bin/bash
# Install macshare on the Mac and check the parts only a Mac can show. Light: about a minute, no build.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
"$here/run.sh" test >/tmp/macshare-test.log 2>&1 && echo "tests OK: $(grep -c '^OK' /tmp/macshare-test.log)" || { echo "TESTS RED"; grep -A12 -E '^(FAIL|ERROR)' /tmp/macshare-test.log | head -40; exit 1; }
"$here/run.sh" install
ms() { python3 "$HOME/mac-share/macshare.py" "$@"; }
echo "--- run on the Mac"; ms run --project ail --purpose "install check" --cpu 1 --mem 50 --minutes 5 -- echo "ran under a booking"
echo "--- a folder-tool client, served by launchd alone"
id=$(MACSHARE_DIR="$HOME/mac-share" MACSHARE_REMOTE=1 ms request --project ail --purpose "launchd check" --cpu 1 --mem 50 --minutes 5)
sleep 20; MACSHARE_DIR="$HOME/mac-share" MACSHARE_REMOTE=1 ms status "$id"; ms release "$id"
echo "--- a waiting reader"; ms inbox --project install-check --wait 1 & sleep 2; ms tell install-check "hello from ail" --project ail; wait
echo "--- readings"; ms board; pgrep -lx Discord || echo "Discord not running"; cat "$HOME/mac-share/broker.err" 2>/dev/null || true
