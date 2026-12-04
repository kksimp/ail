#!/bin/bash
# The VM lease broker on Kaleb's Mac (tools/vm/README.md). From the repository root:
#   tools/vm/run.sh install     copy vmlease.py to ~/vm-lease and start the broker (a launchd agent, every 15 s)
#   tools/vm/run.sh uninstall   stop the broker; ~/vm-lease and its state stay
#   tools/vm/run.sh status      the leases, the queue and the VMs' power
#   tools/vm/run.sh test        the broker's tests against a fake TrueNAS (any machine)
# Installing it is the standing approval for VM switches: the broker powers ail-linux and ail-win on and off by the
# lease rules with no further prompt. It reads the TrueNAS key from the Keychain item truenas-api-key and never stores it.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
store="$HOME/vm-lease"
label=us.voltare.vmlease
plist="$HOME/Library/LaunchAgents/$label.plist"
case "${1:-}" in
install)
  [ "$(uname -s)" = Darwin ] || { echo "install runs on the Mac"; exit 2; }
  security find-generic-password -s truenas-api-key >/dev/null 2>&1 || {
    echo "no Keychain item truenas-api-key: the broker could not power the VMs"; exit 1; }
  mkdir -p "$store/inbox" "$HOME/Library/LaunchAgents"
  cp "$here/vmlease.py" "$store/vmlease.py"
  cp "$here/README.md" "$store/README.md"
  py="$(command -v python3)"
  cat > "$plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>Label</key><string>$label</string>
  <key>ProgramArguments</key><array><string>$py</string><string>$store/vmlease.py</string><string>tick</string></array>
  <key>EnvironmentVariables</key><dict><key>VMLEASE_DIR</key><string>$store</string>
    <key>PATH</key><string>/usr/bin:/bin:/usr/sbin:/sbin:/opt/homebrew/bin</string></dict>
  <key>StartInterval</key><integer>15</integer>
  <key>RunAtLoad</key><true/>
  <key>StandardErrorPath</key><string>$store/broker.err</string>
  <key>StandardOutPath</key><string>$store/broker.out</string>
</dict></plist>
EOF
  launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true
  launchctl bootstrap "gui/$(id -u)" "$plist"
  sleep 5
  VMLEASE_DIR="$store" "$py" "$store/vmlease.py" list
  echo
  echo "Broker installed. Lanes use: python3 ~/vm-lease/vmlease.py (on the Mac) or ~/mnt/vm-lease/vmlease.py (folder tools)."
  echo "If macOS asks whether security may use the Keychain item truenas-api-key, choose Always Allow."
  ;;
uninstall)
  launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true
  rm -f "$plist"
  echo "broker stopped; $store kept"
  ;;
status)
  VMLEASE_DIR="$store" python3 "$store/vmlease.py" list
  ;;
test)
  python3 "$here/test_vmlease.py"
  ;;
*)
  sed -n '2,8p' "$0"; exit 2 ;;
esac
