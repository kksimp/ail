#!/usr/bin/env bash
# std.net.acme against Pebble, Let's Encrypt's test ACME server, on loopback: an account, certificates
# through HTTP-01, DNS-01 (wildcard) and TLS-ALPN-01, renewal information, a renewal and a revocation.
# The TLS-ALPN-01 answer is served by alpn.py (Python's ssl) until std.net's TLS server can serve it.
# Downloads Pebble and pebble-challtestsrv release binaries (Linux x86-64 or ARM64, macOS ARM64) into
# ~/.cache/ail/pebble. Nothing leaves the machine except that download. Not a gate suite.
#   tools/acme-interop/run.sh
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"; root="$here/../.."
ver=v2.8.0
case "$(uname -s)-$(uname -m)" in
    Linux-x86_64) plat=linux-amd64 ;;
    Linux-aarch64 | Linux-arm64) plat=linux-arm64 ;;
    Darwin-arm64) plat=darwin-arm64 ;;
    *) echo "acme-interop: no Pebble build for $(uname -s) $(uname -m)" >&2; exit 2 ;;
esac
cache="${XDG_CACHE_HOME:-$HOME/.cache}/ail/pebble/$ver"
mkdir -p "$cache"
for tool in pebble pebble-challtestsrv; do
    if [ ! -x "$cache/$tool" ]; then
        curl -fsSL "https://github.com/letsencrypt/pebble/releases/download/$ver/$tool-$plat.tar.gz" | tar xz -C "$cache"
        mv "$cache/$tool-$plat/${plat%%-*}/${plat#*-}/$tool" "$cache/$tool"; chmod +x "$cache/$tool"
    fi
done
if [ ! -f "$cache/src/test/config/pebble-config.json" ]; then
    git clone -q --depth 1 --branch "$ver" https://github.com/letsencrypt/pebble.git "$cache/src" 2>/dev/null
fi
work="$(mktemp -d)"; pids=()
trap 'kill "${pids[@]}" 2>/dev/null || true; rm -rf "$work"' EXIT
# Every name resolves to 127.0.0.1; TXT records come from the management API on :8055.
"$cache/pebble-challtestsrv" -defaultIPv4 127.0.0.1 -defaultIPv6 "" -dns01 127.0.0.1:8053 -management 127.0.0.1:8055 \
    -http01 "" -https01 "" -tlsalpn01 "" -doh "" >"$work/cts.log" 2>&1 & pids+=($!)
(cd "$cache/src" && PEBBLE_VA_NOSLEEP=1 PEBBLE_WFE_NONCEREJECT=10 exec "$cache/pebble" \
    -config test/config/pebble-config.json -dnsserver 127.0.0.1:8053) >"$work/pebble.log" 2>&1 & pids+=($!)
python3 -I "$here/alpn.py" "$work" >"$work/alpn.log" 2>&1 & pids+=($!)
for _ in $(seq 50); do curl -fsk --noproxy '*' https://127.0.0.1:14000/dir >/dev/null 2>&1 && break; sleep 0.2; done
# Pebble's HTTPS certificate is from its own test CA; loopback skips any proxy.
export SSL_CERT_FILE="$cache/src/test/certs/pebble.minica.pem" NO_PROXY="localhost,127.0.0.1,*" no_proxy="localhost,127.0.0.1,*"
unset HTTPS_PROXY https_proxy HTTP_PROXY http_proxy
if "$root/ail" run "$here/client.ail" https://localhost:14000/dir "$work"; then
    echo "acme-interop: PASS"
else
    echo "acme-interop: FAIL (Pebble log: last lines)"; tail -n 30 "$work/pebble.log"; exit 1
fi
