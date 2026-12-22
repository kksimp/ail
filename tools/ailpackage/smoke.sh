#!/usr/bin/env bash
# Makes a real package of tests/cases/packages/package_app on this Mac or Linux machine and checks it: the files are
# there, the program starts from the unpacked archive with its hosts and files, and install.sh installs and removes
# (Linux, in a scratch home). From the repository root:
#   tools/ailpackage/smoke.sh
# It signs with nobody's identity and sends nothing anywhere. On macOS a small window opens for a few seconds.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
# TMPDIR ends with a slash on macOS. A `//` in the path would not match the program's path in `pgrep` below.
base="${TMPDIR:-/tmp}"
tmp="$(mktemp -d "${base%/}/ail-package-smoke.XXXXXX")"
started=
finish() { [ -z "$started" ] || kill "$started" 2>/dev/null || true; rm -rf "$tmp"; }
trap finish EXIT
fail() { echo "ailpackage smoke: FAIL: $*" >&2; exit 1; }

cp -R "$root/tests/cases/packages/package_app" "$tmp/src"
"$root/ail" package "$tmp/src" --out "$tmp/dist"
mkdir "$tmp/got"

if [ "$(uname -s)" = Darwin ]; then
    ditto -x -k "$tmp/dist/night-garden-1.2-macos-arm64.zip" "$tmp/got"
    app="$tmp/got/Night Garden.app"
    plutil -lint "$app/Contents/Info.plist" >/dev/null || fail "Info.plist does not parse"
    codesign --verify --deep --strict "$app" || fail "the ad hoc signature does not verify"
    iconutil -c iconset "$app/Contents/Resources/app.icns" -o "$tmp/app.iconset" || fail "app.icns does not read"
    # As Launch Services starts it: no pipe on standard input.
    "$app/Contents/MacOS/AILAppHost" </dev/null >"$tmp/host.log" 2>&1 &
    started=$!
    up=
    for _ in $(seq 1 40); do
        if pgrep -f "$app/Contents/MacOS/night_garden" >/dev/null; then up=1; break; fi
        sleep 0.25
    done
    [ -n "$up" ] || { cat "$tmp/host.log" >&2; fail "the program did not start"; }
    sleep 2
    # It still runs, so it found its files and its window.
    pgrep -f "$app/Contents/MacOS/night_garden" >/dev/null || { cat "$HOME/Library/Logs/Night Garden.log" >&2; fail "the program stopped"; }
else
    tar -xzf "$tmp"/dist/night-garden-1.2-linux-*.tar.gz -C "$tmp/got"
    dir="$(echo "$tmp"/got/night-garden-1.2-linux-*)"
    want='files {"beds":["roses","mint"]}
window true
sound true'
    got="$("$dir/night-garden.sh" --check)"
    [ "$got" = "$want" ] || fail "the program printed: $got"
    export XDG_DATA_HOME="$tmp/data"
    "$dir/install.sh" >/dev/null
    entry="$tmp/data/applications/night-garden.desktop"
    grep -q '^Name=Night Garden$' "$entry" || fail "no desktop entry"
    ! command -v desktop-file-validate >/dev/null 2>&1 || desktop-file-validate "$entry" || fail "the desktop entry is not valid"
    [ "$("$tmp/data/com.example.night-garden/night-garden.sh" --check)" = "$want" ] || fail "the installed app does not start"
    "$tmp/data/com.example.night-garden/install.sh" --remove >/dev/null
    [ ! -e "$entry" ] && [ ! -e "$tmp/data/com.example.night-garden" ] || fail "--remove left files"
fi
echo "ailpackage smoke: ok"
