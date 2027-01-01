#!/bin/sh
# Install AIL on macOS (Apple silicon) or Linux (x86-64, ARM64):
#
#   curl -fsSL https://raw.githubusercontent.com/kksimp/ail/main/install.sh | sh
#
# It downloads the ready-built release, checks its SHA-256 and unpacks it under ~/.ail. It asks nothing and needs no root.
#   AIL_VERSION=v0.3.1   the release to install
#   AIL_INSTALL_DIR=DIR  where to install (default ~/.ail)
#   AIL_NO_PATH=1        don't add DIR/bin to PATH in your shell profile
#   AIL_BASE_URL=URL     download from URL/VERSION/ (a mirror, or a test)
# To remove AIL: delete ~/.ail (and the build cache ~/.cache/ail) and the line the installer added to your profile.
set -eu

default_version=v0.3.1

fail() { echo "install: $*" >&2; exit 1; }

main() {
    version="${AIL_VERSION:-$default_version}"
    case "$version" in v*) ;; *) version="v$version" ;; esac
    dir="${AIL_INSTALL_DIR:-${HOME:?HOME is not set}/.ail}"
    base="${AIL_BASE_URL:-https://github.com/kksimp/ail/releases/download}"

    case "$(uname -s)-$(uname -m)" in
        Darwin-arm64) platform=macos-arm64 ;;
        Darwin-x86_64)
            # A shell under Rosetta reports x86_64 on an Apple silicon Mac.
            if [ "$(sysctl -n hw.optional.arm64 2>/dev/null || true)" = 1 ]; then platform=macos-arm64
            else fail "AIL runs on Apple silicon Macs only, not on Intel Macs"; fi ;;
        Linux-x86_64 | Linux-amd64) platform=linux-x64 ;;
        Linux-aarch64 | Linux-arm64) platform=linux-arm64 ;;
        *) fail "no ready-built AIL for $(uname -s) $(uname -m) (on Windows use install.ps1)" ;;
    esac
    for need in bash tar find cksum; do
        command -v "$need" >/dev/null 2>&1 || fail "\`$need\` is needed and isn't installed"
    done
    if command -v curl >/dev/null 2>&1; then get() { curl -fsSL --retry 3 --connect-timeout 20 --speed-limit 1 --speed-time 60 -o "$2" "$1"; }
    elif command -v wget >/dev/null 2>&1; then get() { wget -q --tries=3 --timeout=60 -O "$2" "$1"; }
    else fail "curl or wget is needed"; fi

    name="ail-$version"
    file="$name-$platform.tar.gz"
    tmp="$(mktemp -d)"
    trap 'rm -rf "$tmp"' EXIT
    echo "install: downloading $file ..."
    get "$base/$version/$file" "$tmp/$file" || fail "can't download $base/$version/$file"
    get "$base/$version/SHA256SUMS" "$tmp/SHA256SUMS" || fail "can't download $base/$version/SHA256SUMS"
    want="$(awk -v f="$file" '$2 == f { print $1 }' "$tmp/SHA256SUMS")"
    [ -n "$want" ] || fail "SHA256SUMS has no line for $file"
    if command -v sha256sum >/dev/null 2>&1; then got="$(sha256sum "$tmp/$file" | cut -d' ' -f1)"
    elif command -v shasum >/dev/null 2>&1; then got="$(shasum -a 256 "$tmp/$file" | cut -d' ' -f1)"
    else fail "sha256sum or shasum is needed to check the download"; fi
    [ "$got" = "$want" ] || fail "the download's SHA-256 is $got, not $want; nothing installed"

    # Unpack beside the final place, then swap, so a stopped install leaves the old toolchain working.
    mkdir -p "$dir/bin" "$dir/versions"
    dir="$(cd "$dir" && pwd)"
    rm -rf "$dir/versions/.new"
    mkdir "$dir/versions/.new"
    tar -xzf "$tmp/$file" -C "$dir/versions/.new"
    "$dir/versions/.new/$name/ail" --version >/dev/null || fail "the downloaded toolchain doesn't run on this system"
    rm -rf "$dir/versions/$version"
    mv "$dir/versions/.new/$name" "$dir/versions/$version"
    rmdir "$dir/versions/.new"
    ln -sfn "$dir/versions/$version/ail" "$dir/bin/ail"
    echo "install: $("$dir/bin/ail" --version) in $dir"

    case ":$PATH:" in *":$dir/bin:"*) echo "install: run: ail new hello"; return 0 ;; esac
    line="export PATH=\"$dir/bin:\$PATH\""
    if [ -n "${AIL_NO_PATH:-}" ]; then
        echo "install: put $dir/bin on your PATH: $line"
        return 0
    fi
    case "$(basename "${SHELL:-sh}")" in
        zsh) profile="${ZDOTDIR:-$HOME}/.zshrc" ;;
        bash) if [ "$(uname -s)" = Darwin ]; then profile="$HOME/.bash_profile"; else profile="$HOME/.bashrc"; fi ;;
        fish) profile="$HOME/.config/fish/config.fish"; line="fish_add_path \"$dir/bin\"" ;;
        *) profile="$HOME/.profile" ;;
    esac
    if ! grep -qF "$dir/bin" "$profile" 2>/dev/null; then
        mkdir -p "$(dirname "$profile")"
        printf '\n# AIL\n%s\n' "$line" >> "$profile" || { echo "install: put $dir/bin on your PATH: $line"; return 0; }
        echo "install: added $dir/bin to PATH in $profile"
    fi
    echo "install: open a new terminal, or run this now: $line"
}

# The whole script is read before anything runs, so a cut-off download does nothing.
main "$@"
