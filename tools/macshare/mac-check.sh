#!/bin/bash
# Install macshare on the Mac and check the parts only a Mac can show. Light: about a minute, no build.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
"$here/run.sh" test >/tmp/macshare-test.log 2>&1 && echo "tests OK: $(grep -c '^OK' /tmp/macshare-test.log)" || { echo "TESTS RED"; grep -A12 -E '^(FAIL|ERROR)' /tmp/macshare-test.log | head -40; exit 1; }
"$here/run.sh" install
ms() { python3 "$HOME/mac-share/macshare.py" "$@"; }
if ms board | grep -q "^running: nothing"; then
echo "--- run on the Mac"; ms run --project ail --purpose "install check" --cpu 1 --mem 50 --minutes 5 -- echo "ran under a booking"
echo "--- a folder-tool client, served by launchd alone"
id=$(MACSHARE_DIR="$HOME/mac-share" MACSHARE_REMOTE=1 ms request --project ail --purpose "launchd check" --cpu 1 --mem 50 --minutes 5)
sleep 20; MACSHARE_DIR="$HOME/mac-share" MACSHARE_REMOTE=1 ms status "$id"; ms release "$id"
else echo "--- SKIPPED the booking checks: a real job holds the Mac"
fi
echo "--- a waiting reader"; ms inbox --project install-check --wait 1 & sleep 2; ms tell install-check "hello from ail" --project ail; wait
echo "--- clean, on throwaway files"
t="$HOME/.cache/macshare-check"; mkdir -p "$t/a"; echo x >"$t/a/f"
clean() { "$HOME/mac-share/clean" --project install-check "$@"; }
wrong() { echo "WRONG: $1"; exit 1; }
clean --own "$HOME/Documents" --rebuild "must be refused" && wrong "listed Documents"
clean --own "$HOME/.cache/MACSHARE-check/a" --rebuild "must be refused" && wrong "took another spelling"
id=$(clean --own "$t/a" --rebuild "this check makes it")
clean --delete "$id" && wrong "deleted a file that just changed"
export MACSHARE_CLEAN_NOW=$(($(date +%s) + 7200))
sleep 60 <"$t/a/f" & sleep 1
clean --delete "$id" && wrong "deleted an open file"
kill $!; wait 2>/dev/null || true
clean; clean --delete "$id"; rmdir "$t"; echo "clean OK"
echo "--- readings"; ms board; pgrep -lx Discord || echo "Discord not running"; cat "$HOME/mac-share/broker.err" 2>/dev/null || true
