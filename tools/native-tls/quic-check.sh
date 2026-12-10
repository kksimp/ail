#!/usr/bin/env bash
# The QUIC TLS handshake (`net.quic_tls`, std.net.105-107, ADR 1505) against aioquic's TLS 1.3 client, CRYPTO
# bytes only (RFC 9001 section 4): every suite, the server's suite order, a HelloRetryRequest, and the refusals
# QUIC asks for (no transport parameters, no or no common ALPN). Both sides must derive the same Handshake and
# 1-RTT secrets, and the client must verify the certificate and Finished. Then the client side
# (`net.quic_tls_client`, std.net.122-124, ADR 1554) against aioquic's TLS server: every suite, a
# HelloRetryRequest for P-256, verification off, and the refusals. Then session tickets and 0-RTT on the
# server (std.net.125-127, ADR 1555) with aioquic's client: resumption, early data accepted with the same
# early secret, a replayed ticket, tickets without early data, and early data no longer allowed. aioquic (BSD-3-Clause, a test tool
# only) is installed into a throwaway virtual environment. Run from the repository root: tools/native-tls/quic-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
python3 -m venv "$tmp/venv" > /dev/null
"$tmp/venv/bin/pip" install -q aioquic==1.9.2 > /dev/null 2>&1
(
  cd "$tmp"
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
  printf "subjectAltName=DNS:a.test\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > a.cnf
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout a.key -out a.csr -subj "/CN=a" 2>/dev/null
  openssl x509 -req -in a.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out a.pem -days 30 -extfile a.cnf 2>/dev/null
)
./ail build tools/native-tls/quic/srv.ail -o "$tmp/srv" > /dev/null
./ail build tools/native-tls/quic/cli.ail -o "$tmp/cli" > /dev/null
./ail build tools/native-tls/quic/srv_early.ail -o "$tmp/srv_early" > /dev/null
fail() { echo "FAIL $1"; echo "$2" | tail -20; exit 1; }
run() { timeout 60 "$tmp/venv/bin/python" -I tools/native-tls/quic/harness.py "$tmp/srv" "$tmp" "$@" 2>&1 || true; }
good() { # name expected-suite server-suites client-suites mode
  local name=$1 want=$2; shift 2
  out=$(run "$@")
  echo "$out" | grep -q "client state CLIENT_POST_HANDSHAKE" || fail "$name" "$out"
  echo "$out" | grep -q "^suite $want" || fail "$name" "$out"
  [ "$(echo "$out" | grep -c "^secret .* match$")" = 4 ] || fail "$name" "$out"
  echo "$out" | grep -q "DIFFER" && fail "$name" "$out"
  echo "$out" | grep -q "^alpn h3" || fail "$name" "$out"
  echo "$out" | grep -q "^server params 0104800075300304800005" || fail "$name" "$out"
  echo "$out" | grep -q "^done .*sni=a.test peer=0f0400010203" || fail "$name" "$out"
  echo "ok   $name"
}
bad() { # name pattern server-suites client-suites mode
  local name=$1 pat=$2; shift 2
  out=$(run "$@")
  echo "$out" | grep -q -- "$pat" || fail "$name" "$out"
  echo "ok   $name"
}
good "default" TLS_AES_256_GCM_SHA384 "" ""
good "aes-128" TLS_AES_128_GCM_SHA256 "" AES_128_GCM_SHA256
good "chacha20" TLS_CHACHA20_POLY1305_SHA256 "" CHACHA20_POLY1305_SHA256
good "server order" TLS_CHACHA20_POLY1305_SHA256 "TLS_CHACHA20_POLY1305_SHA256,TLS_AES_128_GCM_SHA256" \
  AES_256_GCM_SHA384,AES_128_GCM_SHA256,CHACHA20_POLY1305_SHA256
good "hello retry" TLS_AES_256_GCM_SHA384 "" "" hrr
bad "no transport parameters" "^error 109 " "" "" noparams
bad "no alpn" "^error 120 " "" "" noalpn
bad "no common alpn" "^error 120 " "" "" badalpn
crun() { timeout 60 "$tmp/venv/bin/python" -I tools/native-tls/quic/harness_client.py "$tmp/cli" "$tmp" "$@" 2>&1 || true; }
cgood() { # name expected-suite server-suites mode
  local name=$1 want=$2; shift 2
  out=$(crun "$@")
  echo "$out" | grep -q "server state SERVER_POST_HANDSHAKE" || fail "client $name" "$out"
  echo "$out" | grep -q "^suite $want" || fail "client $name" "$out"
  [ "$(echo "$out" | grep -c "^secret .* match$")" = 4 ] || fail "client $name" "$out"
  echo "$out" | grep -q "DIFFER" && fail "client $name" "$out"
  echo "$out" | grep -q "^alpn h3" || fail "client $name" "$out"
  echo "$out" | grep -q "^client params 0104800075300304800005" || fail "client $name" "$out"
  echo "$out" | grep -q "^done suite=$want alpn=h3 peer=0f0400010203" || fail "client $name" "$out"
  echo "ok   client $name"
}
cbad() { # name pattern server-suites mode
  local name=$1 pat=$2; shift 2
  out=$(crun "$@")
  echo "$out" | grep -q -- "$pat" || fail "client $name" "$out"
  echo "ok   client $name"
}
cgood "default (server order)" TLS_AES_256_GCM_SHA384 "" ""
cgood "chacha20" TLS_CHACHA20_POLY1305_SHA256 CHACHA20_POLY1305_SHA256
cgood "aes-128" TLS_AES_128_GCM_SHA256 AES_128_GCM_SHA256
cgood "aes-256" TLS_AES_256_GCM_SHA384 AES_256_GCM_SHA384
cgood "hello retry" TLS_AES_256_GCM_SHA384 "" hrr
cgood "verify off" TLS_AES_256_GCM_SHA384 "" noverify
cbad "wrong name" "^error 42 " "" badname
cbad "no transport parameters" "^error 109 " "" noparams
cbad "no common alpn" "server alert" "" badalpn
eout=$(timeout 120 "$tmp/venv/bin/python" -I tools/native-tls/quic/harness_early.py "$tmp/srv_early" "$tmp" 2>&1 || true)
early() { # name patterns...
  local name=$1; shift
  line=$(echo "$eout" | grep "^$name: ")
  for pat in "$@" "client=CLIENT_POST_HANDSHAKE" "secrets=match" "tickets=1"; do
    echo "$line" | grep -q -- "$pat" || fail "early $name ($pat)" "$eout"
  done
  echo "ok   early $name"
}
early "full" "resumed=false early=false" "max_early=4294967295"
early "resume 0-rtt" "resumed=true early=true data=c0ffee" "accepted=True early_secret_match=True"
early "replay" "resumed=true early=false" "offered=True accepted=False"
early "full, no early" "resumed=false" "max_early=None"
early "resume, ticket without early" "resumed=true early=false" "offered=False"
early "resume, early not allowed now" "resumed=true early=false" "offered=True accepted=False"
echo "quic-check: all passed"
