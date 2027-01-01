#!/usr/bin/env bash
# Test install.sh against archives made by tools/release/package.sh, from a local folder, before anything is public:
#
#   tools/release/test-install.sh DIST      DIST holds this host's archive and SHA256SUMS
#
# A first install, a second one over it, `ail new hello` + `ail run hello`, and the refusals: a changed download, a cut
# one, a missing file, a missing SHA256SUMS line. Nothing is written outside a temporary folder. Needs curl.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
dist="$(cd "${1:?usage: tools/release/test-install.sh DIST}" && pwd)"
tag="v$(head -n 1 "$root/tools/release/VERSION")"
t="$(mktemp -d)"; trap 'rm -rf "$t"' EXIT
fail() { echo "test-install: FAILED: $*" >&2; exit 1; }
mkdir -p "$t/srv/$tag" "$t/home" "$t/run"
cp "$dist"/* "$t/srv/$tag/"
# The shell, HOME and PATH of a new user: nothing of the caller's AIL settings or build cache.
install() { (cd "$t/run" && env -i HOME="$t/home" SHELL=/bin/bash PATH=/usr/bin:/bin AIL_BASE_URL="file://$t/srv" sh "$root/install.sh"); }
use() { (cd "$t/run" && env -i HOME="$t/home" PATH="$t/home/.ail/bin:/usr/bin:/bin" "$@"); }

install >"$t/log" 2>&1 || { cat "$t/log" >&2; fail "the first install"; }
install >>"$t/log" 2>&1 || { cat "$t/log" >&2; fail "the second install"; }
[ "$(cat "$t/home/.bashrc" "$t/home/.bash_profile" 2>/dev/null | grep -c '\.ail/bin')" = 1 ] || fail "PATH wasn't added exactly once"
[ "$(use ail --version | cut -d' ' -f1-3)" = "ail ${tag#v} ($tag" ] || fail "ail --version says $(use ail --version)"
use ail new hello >/dev/null || fail "ail new hello"
[ "$(use ail run hello 2>&1)" = "Hello, world!" ] || fail "ail run hello"
use ail new --app demo >/dev/null || fail "ail new --app demo"
use ail test demo >/dev/null 2>&1 || fail "ail test demo"
# The macOS archive brings std.app's window host (ADR 1898); elsewhere the message says how to build it from here.
if [ "$(uname -s)" = Darwin ]; then
    v="$t/home/.ail/versions/$tag/tools"
    # Both start with no window and no sound.
    [ "$("$v/app-host/macos/build/AIL App Host.app/Contents/MacOS/AILAppHost" --check)" = ready ] || fail "the macOS archive's app host does not start"
    [ "$("$v/audio-host/macos/build/ail-audio-host" --null </dev/null)" = ready ] || fail "the macOS archive's audio host does not start"
else
    said="$(use ail run demo 2>&1 || true)"
    case "$said" in *"bash \"$t/home/.ail/"*"/tools/app-host/linux/run.sh\""*) ;; *) fail "ail run of an app with no host says: $said" ;; esac
fi
# The PATH advice names the installer's bin, which an upgrade keeps, not the version's own folder.
use ail doctor --path | grep -q '/\.ail/bin:' || fail "ail doctor --path says $(use ail doctor --path)"
use ail doctor | grep -q '^ok    path:' || fail "ail doctor doesn't take the installed ail for its own"
[ ! -e "$t/home/.ail/versions/.new" ] || fail "a leftover .new folder"
extra="$(cd "$t/home" && find . -mindepth 1 -maxdepth 1 ! -name .ail ! -name .bashrc ! -name .bash_profile ! -name .cache | tr '\n' ' ')"
[ -z "$extra" ] || fail "written outside the install folder: $extra"

# The pattern list opens with a parenthesis: the bash 3.2 of macOS reads a bare `)` as the end of `$(`.
file="$(cd "$t/srv/$tag" && ls ail-"$tag"-*.tar.gz | while read -r f; do
    case "$(uname -s)-$(uname -m):$f" in (Darwin-arm64:*macos-arm64* | Linux-x86_64:*linux-x64* | Linux-aarch64:*linux-arm64*) echo "$f" ;; esac; done)"
[ -n "$file" ] || fail "no archive for this host in $dist"
# refused WHAT TEXT: the install fails, says TEXT, and the installed toolchain still runs.
refused() {
    rc=0; install >"$t/log" 2>&1 || rc=$?
    [ "$rc" != 0 ] || fail "$1 was installed"
    grep -q "$2" "$t/log" || { cat "$t/log" >&2; fail "$1: the message doesn't say '$2'"; }
    use ail --version >/dev/null || fail "$1 broke the installed toolchain"
}
cp "$t/srv/$tag/$file" "$t/good"; cp "$t/srv/$tag/SHA256SUMS" "$t/sums"
printf x >> "$t/srv/$tag/$file"; refused "a changed download" "nothing installed"
head -c 100000 "$t/good" > "$t/srv/$tag/$file"; refused "a cut download" "nothing installed"
rm "$t/srv/$tag/$file"; refused "a missing archive" "can't download"
cp "$t/good" "$t/srv/$tag/$file"; grep -v "$file" "$t/sums" > "$t/srv/$tag/SHA256SUMS" || true; refused "an archive with no hash" "no line"
rm "$t/srv/$tag/SHA256SUMS"; refused "a missing SHA256SUMS" "can't download"
echo "test-install: all passed ($file)"
