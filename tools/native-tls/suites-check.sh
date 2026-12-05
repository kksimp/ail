#!/usr/bin/env bash
# `l.tls_suites(names)` (std.net.104, ADR 1503) against `openssl s_client`: the server's order wins over the
# client's for TLS 1.3 and TLS 1.2, a suite left out is refused, a version the list names nothing of keeps its
# suites, OpenSSL names work, and `set_certs` keeps the setting. Everything goes through a throwaway CA.
# Needs OpenSSL 1.1.1 or newer (on macOS the Homebrew openssl@3 is used when installed).
# Run from the repository root: tools/native-tls/suites-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
openssl=openssl
if command -v brew > /dev/null && [ -x "$(brew --prefix openssl@3 2>/dev/null)/bin/openssl" ]; then
  openssl="$(brew --prefix openssl@3)/bin/openssl"
fi
tmp=$(mktemp -d)
pids=""
trap 'kill $pids 2>/dev/null || true; rm -rf "$tmp"' EXIT
cd "$tmp"
"$openssl" req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
  -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
leaf() { # name kind
  printf "subjectAltName=DNS:a.test\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature,keyEncipherment\nbasicConstraints=CA:FALSE\n" > "$1.cnf"
  if [ "$2" = rsa ]; then
    "$openssl" req -newkey rsa:2048 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  else
    "$openssl" req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  fi
  "$openssl" x509 -req -in "$1.csr" -CA ca.pem -CAkey ca.key -CAcreateserial -out "$1.pem" -days 30 -extfile "$1.cnf" 2>/dev/null
}
leaf a ec
leaf arsa rsa
cd - > /dev/null
cat > "$tmp/srv.ail" <<'P'
use std.env
use std.fs
use std.net

## Serves with the key kind a[2] and the suites a[3] (comma-separated); "renew" calls set_certs after.
fn main() !
    a := env.args()
    n := if a[2] == "rsa" then "arsa" else "a"
    certs := [net.TlsCert(cert: fs.read_text("{a[1]}/{n}.pem")?, key: fs.read_text("{a[1]}/{n}.key")?)]
    l := net.listen_tls_certs("127.0.0.1:{a[0]}", certs, ["http/1.1"])?
    l.allow_tls12(true)?
    l.tls_suites(a[3].split(","))?
    if a.len() > 4 and a[4] == "renew"
        l.set_certs(certs)?
    while true
        c := l.accept() else err
            continue
        _ := c.read_line() else err
            c.close()
            continue
        body := "tls={c.tls_version()}\n"
        c.write("HTTP/1.1 200 OK\r\ncontent-length: {body.len()}\r\nconnection: close\r\n\r\n{body}") else err
            c.close()
            continue
        c.close()
P
./ail build "$tmp/srv.ail" -o "$tmp/srv" > /dev/null
base=$((20000 + RANDOM % 20000))
start() { # port kind suites [renew]
  "$tmp/srv" "$1" "$tmp" "$2" "$3" "${4:-}" > "$tmp/srv$1.log" 2>&1 &
  pids="$pids $!"
}
start "$base" ec "TLS_AES_256_GCM_SHA384,TLS_CHACHA20_POLY1305_SHA256,TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256,ECDHE-ECDSA-AES256-GCM-SHA384"
start $((base + 1)) rsa "ECDHE-RSA-AES256-GCM-SHA384,TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256"
start $((base + 2)) ec "TLS_AES_128_GCM_SHA256,TLS_ECDHE_ECDSA_WITH_AES_256_GCM_SHA384" renew
sleep 1
fail() { echo "FAIL $1"; echo "$2" | tail -20; exit 1; }
talk() { # port args...
  local port=$1; shift
  printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\n' |
    perl -e 'alarm shift; exec @ARGV' 10 "$openssl" s_client -connect "127.0.0.1:$port" -CAfile "$tmp/ca.pem" \
      -verify_return_error -servername a.test -ign_eof "$@" 2>&1 || true
}
expect() { # name pattern port args...
  local name=$1 pat=$2; shift 2
  out=$(talk "$@")
  echo "$out" | grep -q -- "$pat" || fail "$name" "$out"
  echo "ok   $name"
}
all13=TLS_AES_128_GCM_SHA256:TLS_CHACHA20_POLY1305_SHA256:TLS_AES_256_GCM_SHA384
# TLS 1.3: the server's first suite though the client prefers others; the second when the first isn't offered.
expect "1.3 server order" "Cipher is TLS_AES_256_GCM_SHA384" "$base" -ciphersuites "$all13"
expect "1.3 next in order" "Cipher is TLS_CHACHA20_POLY1305_SHA256" "$base" -ciphersuites TLS_AES_128_GCM_SHA256:TLS_CHACHA20_POLY1305_SHA256
expect "1.3 left out refused" "alert handshake failure" "$base" -ciphersuites TLS_AES_128_GCM_SHA256
# TLS 1.2: the same, for ECDSA and RSA keys.
all12e=ECDHE-ECDSA-AES128-GCM-SHA256:ECDHE-ECDSA-AES256-GCM-SHA384:ECDHE-ECDSA-CHACHA20-POLY1305
expect "1.2 ecdsa server order" "Cipher is ECDHE-ECDSA-CHACHA20-POLY1305" "$base" -tls1_2 -cipher "$all12e"
expect "1.2 ecdsa next in order" "Cipher is ECDHE-ECDSA-AES256-GCM-SHA384" "$base" -tls1_2 -cipher ECDHE-ECDSA-AES128-GCM-SHA256:ECDHE-ECDSA-AES256-GCM-SHA384
expect "1.2 ecdsa left out refused" "alert handshake failure" "$base" -tls1_2 -cipher ECDHE-ECDSA-AES128-GCM-SHA256
all12r=ECDHE-RSA-CHACHA20-POLY1305:ECDHE-RSA-AES128-GCM-SHA256:ECDHE-RSA-AES256-GCM-SHA384
expect "1.2 rsa server order" "Cipher is ECDHE-RSA-AES256-GCM-SHA384" $((base + 1)) -tls1_2 -cipher "$all12r"
expect "1.2 rsa next in order" "Cipher is ECDHE-RSA-AES128-GCM-SHA256" $((base + 1)) -tls1_2 -cipher ECDHE-RSA-CHACHA20-POLY1305:ECDHE-RSA-AES128-GCM-SHA256
expect "1.2 rsa left out refused" "alert handshake failure" $((base + 1)) -tls1_2 -cipher ECDHE-RSA-CHACHA20-POLY1305
# Only TLS 1.2 suites named: TLS 1.3 keeps its own, in the client's order.
expect "1.3 kept, client order" "Cipher is TLS_CHACHA20_POLY1305_SHA256" $((base + 1)) -ciphersuites TLS_CHACHA20_POLY1305_SHA256:TLS_AES_128_GCM_SHA256
# set_certs keeps the order.
expect "renewed 1.3" "Cipher is TLS_AES_128_GCM_SHA256" $((base + 2)) -ciphersuites "TLS_AES_256_GCM_SHA384:$all13"
expect "renewed 1.2" "Cipher is ECDHE-ECDSA-AES256-GCM-SHA384" $((base + 2)) -tls1_2 -cipher "$all12e"
echo "suites-check: all passed"
