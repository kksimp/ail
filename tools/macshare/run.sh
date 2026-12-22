#!/bin/bash
# Shared use of Kaleb's Mac by all his projects (tools/macshare/README.md). From the repository root:
#   tools/macshare/run.sh install     copy macshare.py to ~/mac-share and start the broker (a launchd agent, every 15 s)
#   tools/macshare/run.sh uninstall   stop the broker; ~/mac-share, its bookings and messages stay
#   tools/macshare/run.sh test        the tests (any machine)
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
store="$HOME/mac-share"
label=us.voltare.macshare
plist="$HOME/Library/LaunchAgents/$label.plist"
case "${1:-}" in
install)
  [ "$(uname -s)" = Darwin ] || { echo "install runs on the Mac"; exit 2; }
  mkdir -p "$store/inbox" "$store/files" "$HOME/Library/LaunchAgents"
  # Copy then rename: a job that is starting never reads half a file.
  for f in cleanup.py macshare.py README.md; do cp "$here/$f" "$store/.$f.new" && mv "$store/.$f.new" "$store/$f"; done
  py="$(command -v python3)"
  # `clean` is its own command so that Kaleb can allow it alone, without allowing python3.
  printf '#!/bin/sh\nexec "%s" "%s/macshare.py" clean "$@"\n' "$py" "$store" > "$store/.clean.new"
  chmod +x "$store/.clean.new" && mv "$store/.clean.new" "$store/clean"
  cat > "$plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>$label</string>
  <key>ProgramArguments</key><array><string>$py</string><string>$store/macshare.py</string><string>tick</string></array>
  <key>EnvironmentVariables</key><dict><key>MACSHARE_DIR</key><string>$store</string>
    <key>PATH</key><string>/usr/bin:/bin:/usr/sbin:/sbin</string></dict>
  <key>StartInterval</key><integer>15</integer>
  <key>RunAtLoad</key><true/>
  <key>StandardErrorPath</key><string>$store/broker.err</string>
  <key>StandardOutPath</key><string>/dev/null</string>
</dict></plist>
PLIST
  launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true
  sleep 1
  launchctl bootstrap "gui/$(id -u)" "$plist"
  sleep 3
  launchctl print "gui/$(id -u)/$label" | grep -E "state|last exit code|runs ="
  "$py" "$store/macshare.py" board
  ;;
uninstall)
  launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true
  rm -f "$plist"
  echo "broker stopped; $store kept"
  ;;
test)
  # each test has its own folder, so they run four at a time; xargs fails if any test does
  for t in macshare cleanup; do
    sed -n "s/^    def \(test_[a-z_0-9]*\).*/test_$t.Case.\1/p" "$here/test_$t.py"
  done | (cd "$here" && PYTHONDONTWRITEBYTECODE=1 xargs -P 4 -n 1 python3 -m unittest)
  ;;
*)
  sed -n '2,5p' "$0"; exit 2 ;;
esac
