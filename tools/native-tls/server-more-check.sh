#!/usr/bin/env bash
# The TLS server's certificate sets, tickets, TLS 1.2, ACME challenge certificates, OCSP stapling and client certificates (std.net.97-102, ADRs 1531-1536) against outside
# clients: `openssl s_client` picks a certificate by SNI (exact, wildcard, default, RSA-PSS for a client that
# accepts only that), resumes a session from a ticket with each TLS 1.3 suite, and speaks TLS 1.2 with each
# ECDHE suite, both groups and both key kinds; an ACME TLS-ALPN-01 client gets the challenge certificate; a client sending status_request gets the stapled OCSP response; a listener requiring client certificates takes good ones and refuses the rest; `curl --tls-max 1.2` fetches a line. A listener that hasn't
# called `allow_tls12` refuses TLS 1.2. Everything goes through a throwaway CA.
# Needs OpenSSL 1.1.1 or newer (on macOS the Homebrew openssl@3 is used when installed).
# Run from the repository root: tools/native-tls/server-more-check.sh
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
leaf() { # name kind san
  printf "subjectAltName=%s\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature,keyEncipherment\nbasicConstraints=CA:FALSE\n" "$3" > "$1.cnf"
  if [ "$2" = rsa ]; then
    "$openssl" req -newkey rsa:2048 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  else
    "$openssl" req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  fi
  "$openssl" x509 -req -in "$1.csr" -CA ca.pem -CAkey ca.key -CAcreateserial -out "$1.pem" -days 30 -extfile "$1.cnf" 2>/dev/null
}
leaf a ec "DNS:a.test,DNS:localhost"
leaf wild ec "DNS:*.b.test"
leaf arsa rsa "DNS:a.test,DNS:localhost"
# Client certificates (std.net.102): alice (ECDSA) and bob (RSA) from the CA, mallory from another CA,
# and eve with a server-only certificate.
"$openssl" req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca2.key -out ca2.pem \
  -subj "/CN=Other CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
client() { # name kind ca eku
  printf "extendedKeyUsage=%s\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" "$4" > "$1.cnf"
  if [ "$2" = rsa ]; then
    "$openssl" req -newkey rsa:2048 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  else
    "$openssl" req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$1.key" -out "$1.csr" -subj "/CN=$1" 2>/dev/null
  fi
  "$openssl" x509 -req -in "$1.csr" -CA "$3.pem" -CAkey "$3.key" -CAcreateserial -out "$1.pem" -days 30 -extfile "$1.cnf" 2>/dev/null
}
client alice ec ca clientAuth
client bob rsa ca clientAuth
client mallory ec ca2 clientAuth
client eve ec ca serverAuth
# An ACME TLS-ALPN-01 challenge certificate for a.test (RFC 8737): self-signed, with the critical
# acmeIdentifier extension holding a 32-byte key authorization digest.
"$openssl" req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout acme.key -out acme.pem \
  -subj "/CN=acme" -days 7 -addext "subjectAltName=DNS:a.test" \
  -addext "1.3.6.1.5.5.7.1.31=critical,DER:0420$(printf '%064d' 7)" 2>/dev/null
# An OCSP response from the CA saying a.test's certificate is good, for stapling (std.net.101).
printf "V\t301231000000Z\t\t%s\tunknown\t/CN=a\n" "$("$openssl" x509 -in a.pem -noout -serial | cut -d= -f2)" > ocsp.idx
"$openssl" ocsp -issuer ca.pem -cert a.pem -reqout ocsp.req > /dev/null 2>&1
"$openssl" ocsp -index ocsp.idx -rsigner ca.pem -rkey ca.key -CA ca.pem -reqin ocsp.req -respout a.ocsp -ndays 1 > /dev/null 2>&1
cd - > /dev/null
cat > "$tmp/srv.ail" <<'P'
use std.env
use std.fs
use std.net

fn pair(dir str, n str) net.TlsCert ! fs.IoError
    net.TlsCert(cert: fs.read_text("{dir}/{n}.pem")?, key: fs.read_text("{dir}/{n}.key")?)

## Answers each connection's first line with what the handshake agreed.
fn main() !
    a := env.args()
    certs := if a[2] == "rsa" then [pair(a[1], "arsa")?] else [pair(a[1], "a")?, pair(a[1], "acme")?, pair(a[1], "wild")?, pair(a[1], "arsa")?]
    l := net.listen_tls_certs("127.0.0.1:{a[0]}", certs, ["http/1.1"])?
    if a[3] == "tls12" or a[3] == "mtls"
        l.allow_tls12(true)?
    if a[3] == "mtls"
        l.verify_clients(fs.read_text("{a[1]}/ca.pem")?, true)?
    if a[2] != "rsa"
        l.set_ocsp(0, fs.read_bytes("{a[1]}/a.ocsp")?)?
    while true
        c := l.accept() else err
            continue
        _ := c.read_line() else err
            c.close()
            continue
        body := "sni={c.server_name()} resumed={c.resumed()} tls={c.tls_version()} client={c.client_name()}\n"
        c.write("HTTP/1.1 200 OK\r\ncontent-length: {body.len()}\r\nconnection: close\r\n\r\n{body}") else err
            c.close()
            continue
        c.close()
P
./ail build "$tmp/srv.ail" -o "$tmp/srv" > /dev/null
base=$((20000 + RANDOM % 20000))
start() { # port kind tls12
  "$tmp/srv" "$1" "$tmp" "$2" "$3" > "$tmp/srv$1.log" 2>&1 &
  pids="$pids $!"
}
start "$base" mixed tls12
start $((base + 1)) rsa tls12
start $((base + 2)) mixed only13
start $((base + 3)) mixed mtls
sleep 1
fail() { echo "FAIL $1"; echo "$2" | tail -20; exit 1; }
# An outside client, stopped after 10 seconds.
talk() { # port args...
  local port=$1; shift
  printf 'GET / HTTP/1.1\r\nHost: x\r\n\r\n' |
    perl -e 'alarm shift; exec @ARGV' 10 "$openssl" s_client -connect "127.0.0.1:$port" -CAfile "$tmp/ca.pem" \
      ${verify--verify_return_error} -ign_eof "$@" 2>&1 || true
}
expect() { # name pattern port args...
  local name=$1 pat=$2; shift 2
  out=$(talk "$@")
  echo "$out" | grep -q -- "$pat" || fail "$name" "$out"
  echo "ok   $name"
}
# SNI (std.net.97).
expect "sni exact" "sni=a.test" "$base" -servername a.test
expect "sni wildcard" "subject=CN *= *wild" "$base" -servername x.b.test
expect "sni default" "subject=CN *= *a$" "$base" -servername other.test
expect "sni rsa-pss only" "Peer signature type: \(RSA-PSS\|rsa_pss_rsae_sha256\)" "$base" -servername a.test -sigalgs rsa_pss_rsae_sha256
# Tickets (std.net.98), each TLS 1.3 suite.
for cs in TLS_AES_128_GCM_SHA256 TLS_AES_256_GCM_SHA384 TLS_CHACHA20_POLY1305_SHA256; do
  rm -f "$tmp/sess.pem"
  expect "full $cs" "resumed=false" "$base" -servername a.test -ciphersuites "$cs" -sess_out "$tmp/sess.pem"
  expect "resumed $cs" "resumed=true" "$base" -servername a.test -ciphersuites "$cs" -sess_in "$tmp/sess.pem"
done
expect "ticket for another name" "resumed=false" "$base" -servername x.b.test -sess_in "$tmp/sess.pem"
expect "ticket after HelloRetryRequest" "resumed=false" "$base" -servername a.test -sess_in "$tmp/sess.pem" -groups P-256:X25519
# TLS 1.2 (std.net.99): each suite and group, ECDSA and RSA keys.
for cs in ECDHE-ECDSA-AES128-GCM-SHA256 ECDHE-ECDSA-AES256-GCM-SHA384 ECDHE-ECDSA-CHACHA20-POLY1305; do
  # Both groups offered picks X25519; P-256 alone picks P-256. (In TLS 1.2 a client verifies an ECDSA P-256
  # certificate only when it offers P-256 among its groups, RFC 8422.)
  for g in X25519:P-256 P-256; do
    expect "1.2 $cs $g" "tls=1.2" "$base" -servername a.test -tls1_2 -cipher "$cs" -groups "$g"
  done
done
for cs in ECDHE-RSA-AES128-GCM-SHA256 ECDHE-RSA-AES256-GCM-SHA384 ECDHE-RSA-CHACHA20-POLY1305; do
  expect "1.2 $cs" "tls=1.2" $((base + 1)) -servername a.test -tls1_2 -cipher "$cs"
done
expect "1.2 rsa pkcs1" "tls=1.2" $((base + 1)) -servername a.test -tls1_2 -sigalgs RSA+SHA256
expect "1.2 rsa pss" "Peer signature type: \(RSA-PSS\|rsa_pss_rsae_sha256\)" $((base + 1)) -servername a.test -tls1_2 -sigalgs rsa_pss_rsae_sha256
expect "1.2 sni" "subject=CN *= *wild" "$base" -servername x.b.test -tls1_2
expect "1.3 still preferred" "tls=1.3" "$base" -servername a.test
expect "1.2 refused without allow_tls12" "alert protocol version" $((base + 2)) -servername a.test -tls1_2
expect "1.2 ecdsa without P-256" "alert handshake failure" "$base" -servername a.test -tls1_2 -groups X25519
expect "1.2 cbc refused" "alert handshake failure" "$base" -servername a.test -tls1_2 -cipher ECDHE-ECDSA-AES128-SHA256
# ACME TLS-ALPN-01 (std.net.100): the challenge certificate goes only to `acme-tls/1` alone, by exact
# name; it is self-signed, so these handshakes skip verification.
verify=""
expect "acme challenge" "subject=CN *= *acme" "$base" -servername a.test -alpn acme-tls/1
expect "acme protocol" "ALPN protocol: acme-tls/1" "$base" -servername a.test -alpn acme-tls/1
expect "acme over 1.2" "subject=CN *= *acme" "$base" -servername a.test -alpn acme-tls/1 -tls1_2
expect "acme other name" "alert number 120\|no application protocol" "$base" -servername x.b.test -alpn acme-tls/1
expect "acme not alone" "subject=CN *= *a$" "$base" -servername a.test -alpn acme-tls/1,http/1.1
unset verify
expect "acme not for others" "subject=CN *= *a$" "$base" -servername a.test
# OCSP stapling (std.net.101): the response goes to a client that asks, over TLS 1.3 and 1.2.
expect "ocsp stapled" "OCSP Response Status: successful" "$base" -servername a.test -status
expect "ocsp stapled 1.2" "OCSP Response Status: successful" "$base" -servername a.test -status -tls1_2
expect "ocsp only when asked" "subject=CN *= *a$" "$base" -servername a.test
out=$(talk "$base" -servername x.b.test -status)
echo "$out" | grep -q "sni=x.b.test" || fail "ocsp not for other pairs" "$out"
if echo "$out" | grep -q "OCSP Response Status"; then fail "ocsp not for other pairs" "$out"; fi
echo "ok   ocsp not for other pairs"
# Client certificates (std.net.102), required, over TLS 1.3 and 1.2.
m=$((base + 3))
for v in -tls1_3 -tls1_2; do
  expect "mtls ecdsa $v" "client=alice" "$m" -servername a.test -cert "$tmp/alice.pem" -key "$tmp/alice.key" "$v"
  expect "mtls rsa $v" "client=bob" "$m" -servername a.test -cert "$tmp/bob.pem" -key "$tmp/bob.key" "$v"
  expect "mtls other CA $v" "alert bad certificate\|alert number 42" "$m" -servername a.test -cert "$tmp/mallory.pem" -key "$tmp/mallory.key" "$v"
  expect "mtls server-only certificate $v" "alert bad certificate\|alert number 42" "$m" -servername a.test -cert "$tmp/eve.pem" -key "$tmp/eve.key" "$v"
done
expect "mtls none 1.3" "certificate required\|alert number 116" "$m" -servername a.test
expect "mtls none 1.2" "alert handshake failure" "$m" -servername a.test -tls1_2
expect "mtls rsa pkcs1 1.2" "client=bob" "$m" -servername a.test -cert "$tmp/bob.pem" -key "$tmp/bob.key" -tls1_2 -client_sigalgs RSA+SHA256
if command -v curl > /dev/null; then
  out=$(curl -sS --max-time 10 --cacert "$tmp/ca.pem" --tls-max 1.2 "https://localhost:$base/" 2>&1 || true)
  echo "$out" | grep -q "tls=1.2" || fail "curl --tls-max 1.2" "$out"
  echo "ok   curl --tls-max 1.2"
fi
echo "server-more-check: all passed"
