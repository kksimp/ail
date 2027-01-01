#!/usr/bin/env bash
# Build the ready-built toolchain downloads of a release: one archive per host, and SHA256SUMS. From the repository root:
#
#   tools/release/package.sh OUTDIR [--bins DIR] [--sign IDENTITY] [--platforms LIST]
#
# An archive holds the committed tree (HEAD, without the test corpus and benchmark tools) and the native CLI already
# built into .native/, so `ail` runs without a seed and without the minutes the first build takes.
# --bins DIR      take ail-seed-TARGET[.exe] from DIR instead of building them (they must come from HEAD's sources).
# --sign IDENTITY codesign the macOS binary with a Developer ID (macOS only); with NOTARY_KEY, NOTARY_KEY_ID and
#                 NOTARY_ISSUER set it is also notarized.
# --platforms     comma-separated: macos-arm64, linux-x64, linux-arm64, windows-x64 (default: all four).
# The builds are reproducible, so one host builds every target. Nothing is published: upload OUTDIR's files to the release.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
usage="usage: tools/release/package.sh OUTDIR [--bins DIR] [--sign IDENTITY] [--platforms LIST]"
out="${1:?$usage}"; shift
bins=""; sign=""; platforms="macos-arm64,linux-x64,linux-arm64,windows-x64"
while [ $# -gt 0 ]; do
    case "$1" in
        --bins) bins="${2:?$usage}"; shift ;;
        --sign) sign="${2:?$usage}"; shift ;;
        --platforms) platforms="${2:?$usage}"; shift ;;
        *) echo "package: unknown option $1" >&2; exit 2 ;;
    esac
    shift
done
die() { echo "package: $*" >&2; exit 1; }
[ -z "$(git status --porcelain --untracked-files=no)" ] || die "the tree has uncommitted changes; the archives are made from HEAD"
command -v zip >/dev/null 2>&1 || die "install zip first"
sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }

version="$(head -n 1 tools/release/VERSION)"
tag="v$version"
# The installers name the release they download when no version is asked for; a release must not leave them behind.
grep -q "^default_version=$tag\$" install.sh || die "install.sh's default_version isn't $tag"
grep -q "^\$DefaultVersion = '$tag'\$" install.ps1 || die "install.ps1's \$DefaultVersion isn't $tag"
commit="$(git rev-parse --short=12 HEAD)"
export T; T="$(git log -1 --format=%ct HEAD)"
seed_tag="$(head -n 1 tools/release/SEED_TAG)"
mkdir -p "$out"; out="$(cd "$out" && pwd)"
work="$(mktemp -d)"; trap 'rm -rf "$work"' EXIT

if [ -z "$bins" ]; then
    ./ail help >/dev/null   # .native/ail: the tree's own stage 2
    bins="$work/bins"; mkdir -p "$bins"
fi

for platform in $(printf '%s' "$platforms" | tr ',' ' '); do
    exe=""
    case "$platform" in
        macos-arm64) target=aarch64-macos ;;
        linux-x64) target=x86_64-linux ;;
        linux-arm64) target=aarch64-linux ;;
        windows-x64) target=x86_64-windows; exe=.exe ;;
        *) die "unknown platform '$platform'" ;;
    esac
    bin="$bins/ail-seed-$target$exe"
    if [ ! -f "$bin" ]; then
        [ "$bins" = "$work/bins" ] || die "no $bin"
        echo "package: building $target ..." >&2
        AIL_ROOT="$root" AIL_COMPILER="$root/compiler" .native/ail build compiler/main.ail compiler/rt/native "$target" 0 0 std > "$bin.hex" || die "the build for $target failed"
        perl -ne 'chomp; print pack("H*", $_)' < "$bin.hex" > "$bin"
        rm -f "$bin.hex"
    fi

    name="ail-$tag"
    stage="$work/$platform"; mkdir -p "$stage"
    git archive --format=tar --prefix="$name/" HEAD -- . \
        ':(exclude)tests' ':(exclude)corpus' ':(exclude).github' \
        ':(exclude)tools/agentbench' ':(exclude)tools/tokbench' ':(exclude)tools/perfbench' ':(exclude)tools/bench' |
        tar -xf - -C "$stage"
    d="$stage/$name"
    mkdir -p "$d/.native"
    cp "$bin" "$d/.native/ail$exe"
    chmod 755 "$d/.native/ail$exe"
    # The macOS package carries the hosts of std.app and std.audio: building them needs Xcode's tools, which a user may
    # not have (ADR 1898). Only a Mac can build them, so the released macOS archive is made on one.
    app="$d/tools/app-host/macos/build/AIL App Host.app"
    audio="$d/tools/audio-host/macos/build/ail-audio-host"
    if [ "$platform" = macos-arm64 ]; then
        if [ "$(uname -s)" = Darwin ]; then
            bash "$d/tools/app-host/macos/run.sh"
            [ -x "$app/Contents/MacOS/AILAppHost" ] || die "the app host was not built"
            bash "$d/tools/audio-host/macos/run.sh"
            [ -x "$audio" ] || die "the audio host was not built"
        else
            echo "package: NOT for release: the macOS archive has no app or audio host (build it on a Mac)" >&2
        fi
    fi
    if [ "$platform" = macos-arm64 ] && [ -n "$sign" ]; then
        [ "$(uname -s)" = Darwin ] || die "--sign needs macOS"
        codesign --force --options runtime --timestamp --sign "$sign" "$d/.native/ail"
        codesign --verify --strict "$d/.native/ail"
        # Inside out: the relay, then the bundle around it.
        codesign --force --options runtime --timestamp --sign "$sign" "$app/Contents/MacOS/ail-app-relay"
        codesign --force --options runtime --timestamp --sign "$sign" "$app"
        codesign --verify --deep --strict "$app"
        # Recording under the hardened runtime needs its entitlement (std.audio.15).
        cat >"$work/audio.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict><key>com.apple.security.device.audio-input</key><true/></dict></plist>
PLIST
        codesign --force --options runtime --timestamp --entitlements "$work/audio.plist" --sign "$sign" "$audio"
        codesign --verify --strict "$audio"
        if [ -n "${NOTARY_KEY:-}" ]; then
            mkdir -p "$work/notarize"
            cp "$d/.native/ail" "$audio" "$work/notarize/"
            cp -R "$app" "$work/notarize/"
            ditto -c -k "$work/notarize" "$work/notarize.zip"
            xcrun notarytool submit "$work/notarize.zip" --key "$NOTARY_KEY" --key-id "${NOTARY_KEY_ID:?}" \
                --issuer "${NOTARY_ISSUER:?}" --wait --timeout 30m | tee "$work/notary.log"
            grep -q "status: Accepted" "$work/notary.log" || die "notarization wasn't accepted"
            xcrun stapler staple "$app"
            xcrun stapler validate "$app"
            spctl --assess --type execute -vv "$app"
        fi
        # Both signed hosts start, with no window and no sound.
        [ "$("$app/Contents/MacOS/AILAppHost" --check)" = ready ] || die "the signed app host does not start"
        [ "$("$audio" --null </dev/null)" = ready ] || die "the signed audio host does not start"
    fi
    echo "$tag $commit" > "$d/tools/release/RELEASE"
    # What ./ail and ail.ps1 read to decide that the CLI needs no rebuild (ADR 1208).
    echo 2 > "$d/.native/ail.stage"
    echo "$seed_tag" > "$d/.native/seed.tag"
    if [ "$platform" != windows-x64 ]; then
        # ./ail's src_stamp. It ships so that a toolchain in a read-only folder never has to write it.
        (cd "$d" && find compiler std -name '*.ail' ! -name '.*' -type f -exec cksum {} + | LC_ALL=C sort -k 3 | cksum) > "$d/.native/ail.src"
    fi
    # The same commit gives the same bytes: every file gets the commit's time and the same mode, the names go in sorted,
    # and the archive keeps no owner and no gzip time. (A --sign'd macOS binary carries Apple's timestamp, so it differs.)
    # The CLI is 60 s newer: ail.ps1 keeps a CLI newer than every source and writes its own stamp.
    chmod -R u=rwX,go=rX "$stage/$name"
    find "$stage/$name" -exec env TZ=UTC perl -e 'utime $ENV{T}, $ENV{T}, @ARGV' {} +
    T=$((T + 60)) perl -e 'utime $ENV{T}, $ENV{T}, $ARGV[0] or die' "$d/.native/ail$exe"

    (cd "$stage" && find "$name" | LC_ALL=C sort) > "$work/list"
    if [ "$platform" = windows-x64 ]; then
        file="$name-$platform.zip"
        rm -f "$out/$file"
        (cd "$stage" && TZ=UTC zip -q -X -D "$out/$file" -@ < "$work/list")
    else
        file="$name-$platform.tar.gz"
        # No owner of the building machine, and no AppleDouble files from a Mac.
        if tar --version 2>/dev/null | grep -q GNU; then own=(--owner=0 --group=0 --numeric-owner); else own=(--uid 0 --gid 0 --uname "" --gname ""); fi
        (cd "$stage" && COPYFILE_DISABLE=1 tar --format=ustar "${own[@]}" --no-recursion -cf - -T "$work/list") | gzip -n > "$out/$file"
    fi
    echo "package: wrote $out/$file" >&2
done

: > "$out/SHA256SUMS"
for f in "$out"/ail-"$tag"-*; do echo "$(sha "$f")  $(basename "$f")" >> "$out/SHA256SUMS"; done
cat "$out/SHA256SUMS"
