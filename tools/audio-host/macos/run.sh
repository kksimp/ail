#!/usr/bin/env bash
# Builds the std.audio host for macOS (ADR 0949). From the repository root:
#   tools/audio-host/macos/run.sh           # build only
#   tools/audio-host/macos/run.sh --beep    # build, then play a half-second 440 Hz tone
#   tools/audio-host/macos/run.sh --check   # also build the host written in AIL (ail/, ADR 1711) and run check.ail on both, without the microphone
#   tools/audio-host/macos/run.sh --input   # the microphone part of check.ail on both; needs nobody, ends within minutes
#   tools/audio-host/macos/run.sh --mic     # does macOS ask for the microphone? Four questions to answer, on both hosts
# Needs the Xcode command line tools (swiftc); no third-party packages.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exe="$here/build/ail-audio-host"
[ "$(uname -s)" = Darwin ] || { echo "audio-host: macOS only" >&2; exit 2; }
[ "$(uname -m)" = arm64 ] || { echo "audio-host: Apple Silicon only (ADR 0004)" >&2; exit 2; }
command -v swiftc >/dev/null 2>&1 || { echo "audio-host: install the Xcode command line tools (xcode-select --install)" >&2; exit 2; }
if [ ! -x "$exe" ] || [ -n "$(find "$here/Sources" "$here/run.sh" -newer "$exe" 2>/dev/null | head -n 1)" ]; then
    echo "audio-host: building $exe" >&2
    mkdir -p "$here/build"
    swiftc -O -target arm64-apple-macos13 -framework AVFoundation -framework CoreAudio "$here"/Sources/*.swift -o "$exe"
fi
if [ "${1:-}" = "--check" ] || [ "${1:-}" = "--input" ]; then
    root="$(cd "$here/../../.." && pwd)"
    new="$here/build/ail-audio-host-ail"
    "$root/ail" build "$here/ail" -o "$new"
    part="--output"
    [ "$1" = "--check" ] || part="--input"
    bad=0
    # Each host on its own: one that fails does not keep the other from its turn.
    for host in "$exe" "$new"; do
        echo "== $(basename "$host")"
        if [ "$part" = "--input" ]; then
            # What macOS says first, stopped after 15 seconds: any of these calls can hang too.
            "$host" --about &
            about=$!
            ( sleep 15; kill -9 "$about" ) 2>/dev/null &
            stop=$!
            wait "$about" || echo "FAIL about: ended with $?"
            kill "$stop" 2>/dev/null || true
        fi
        AIL_AUDIO_HOST="$host" "$root/ail" run "$root/tools/audio-host/check.ail" "$part" || { bad=1; }
    done
    if [ "$part" = "--input" ] && [ "$bad" = 1 ]; then
        echo "== started from"
        p=$$
        while [ "$p" -gt 1 ]; do
            ps -o pid=,comm= -p "$p"
            p="$(ps -o ppid= -p "$p" | tr -d ' ')"
            [ -n "$p" ] || break
        done
        echo "== what macOS logged about the microphone permission"
        /usr/bin/log show --last 3m --style compact --predicate 'subsystem == "com.apple.TCC" AND eventMessage CONTAINS "kTCCServiceMicrophone"' 2>/dev/null | tail -n 12 | cut -c1-600 || true
    fi
    exit "$bad"
fi
if [ "${1:-}" = "--mic" ]; then
    root="$(cd "$here/../../.." && pwd)"
    new="$here/build/ail-audio-host-ail"
    check="$here/build/mic-check"
    "$root/ail" build "$here/ail" -o "$new"
    "$root/ail" build "$root/tools/audio-host/mic.ail" -o "$check"
    bad=0
    n=0
    for want in allow refuse; do
        for host in "$exe" "$new"; do
            n=$((n + 1))
            press="Allow"
            [ "$want" = allow ] || press="Don't Allow"
            # Each has an id of its own, so the answers given to other apps are not touched.
            id="us.voltare.ail.mic-check-$n"
            app="$here/build/mic/AIL Microphone Check $n.app"
            log="$here/build/mic/$n.log"
            rm -rf "$app" "$log"
            mkdir -p "$app/Contents/MacOS"
            cp "$check" "$app/Contents/MacOS/mic-check"
            # The answer belongs to the app wherever its host is: outside the bundle for one answer, inside for the other.
            at="$host"
            if [ "$want" = refuse ]; then
                at="$app/Contents/MacOS/ail-audio-host"
                cp "$host" "$at"
            fi
            cat >"$app/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>mic-check</string>
<key>CFBundleIdentifier</key><string>$id</string>
<key>CFBundleName</key><string>AIL Microphone Check $n</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>LSUIElement</key><true/>
<key>NSMicrophoneUsageDescription</key><string>Check $n of 4: press $press.</string>
</dict></plist>
PLIST
            [ "$want" = allow ] || codesign --force --sign - "$at" 2>/dev/null
            codesign --force --sign - "$app" 2>/dev/null
            tccutil reset Microphone "$id" >/dev/null 2>&1 || true
            echo "== $n of 4 ($(basename "$host")): press $press"
            open -W -n "$app" --args "$log" "$want" "$at" || true
            line="$(cat "$log" 2>/dev/null || echo "FAIL the check ended without an answer")"
            echo "$line"
            case "$line" in FAIL*) bad=1 ;; esac
            tccutil reset Microphone "$id" >/dev/null 2>&1 || true
        done
    done
    rm -rf "$here/build/mic"
    [ "$bad" = 0 ] && echo "MIC OK" || echo "MIC FAILED"
    exit "$bad"
fi
if [ "${1:-}" = "--beep" ]; then
    root="$(cd "$here/../../.." && pwd)"
    AIL_AUDIO_HOST="$exe" exec "$root/ail" run "$root/tools/audio-host/beep.ail"
fi
