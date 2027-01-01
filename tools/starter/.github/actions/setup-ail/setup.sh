#!/usr/bin/env bash
# Downloads AIL release $VERSION for this runner, checks it against the release's SHA256SUMS and adds it to PATH.
# AIL_DOWNLOAD_BASE replaces the GitHub release address (for tests and mirrors).
set -euo pipefail
: "${VERSION:?set VERSION to a release tag such as v0.3.0}"

case "$RUNNER_OS-$RUNNER_ARCH" in
    Linux-X64) name="ail-$VERSION-linux-x64.tar.gz" ;;
    Linux-ARM64) name="ail-$VERSION-linux-arm64.tar.gz" ;;
    macOS-ARM64) name="ail-$VERSION-macos-arm64.tar.gz" ;;
    Windows-X64) name="ail-$VERSION-windows-x64.zip" ;;
    *) echo "::error::AIL has no download for $RUNNER_OS $RUNNER_ARCH" >&2; exit 1 ;;
esac

base="${AIL_DOWNLOAD_BASE:-https://github.com/kksimp/ail/releases/download/$VERSION}"
dir="$RUNNER_TEMP/ail"
mkdir -p "$dir"
cd "$dir"
curl -fsSL --retry 3 -o "$name" "$base/$name"
curl -fsSL --retry 3 -o SHA256SUMS "$base/SHA256SUMS"

awk -v n="$name" '$2 == n || $2 == "*" n' SHA256SUMS > want
[ -s want ] || { echo "::error::SHA256SUMS does not list $name" >&2; exit 1; }
if command -v sha256sum >/dev/null 2>&1; then sha256sum -c want; else shasum -a 256 -c want; fi

case "$name" in
    *.zip) 7z x -y "$name" >/dev/null ;;
    *) tar -xzf "$name" ;;
esac

bin="$dir/ail-$VERSION"
if [ "$RUNNER_OS" = Windows ]; then
    bin="$(cygpath -w "$bin")"
    # v0.3.0 on Windows can take its own ready-built compiler for out of date and try to rebuild it, which fails here.
    echo "AIL_NATIVE_FRESH=1" >> "$GITHUB_ENV"
fi
echo "$bin" >> "$GITHUB_PATH"
