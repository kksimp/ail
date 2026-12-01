#!/usr/bin/env bash
# ECDSA P-384 certificate and CertificateVerify signatures (ADR 1404, tls_ecv.ail): the native client
# fetches from a local `openssl s_server` whose chain is P-384 with SHA-384 signatures, and must refuse
# the same chain when the CA is another one. Run from anywhere: tools/native-net/tls-p384-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
pids=""
trap 'kill $pids 2>/dev/null || true; rm -rf "$tmp"' EXIT
(
  cd "$tmp"
  for ca in ca other; do
    openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:secp384r1 -sha384 -nodes -keyout $ca.key -out $ca.pem \
      -subj "/CN=AIL P384 CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
      -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
  done
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:secp384r1 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=example.test" 2>/dev/null
  printf "subjectAltName=DNS:example.test,IP:127.0.0.1\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > ext.cnf
  openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -sha384 -extfile ext.cnf 2>/dev/null
)
cat > "$tmp/get.ail" <<'P'
use std.net

fn main() !
    r := net.get(env.args()[0]) else err
        print("{err.kind}")
        return
    print("status {r.status}")
P
./ail build "$tmp/get.ail" -o "$tmp/client" > /dev/null
tls=$((20000 + RANDOM % 20000))
openssl s_server -accept "$tls" -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -www -tls1_3 > "$tmp/server.log" 2>&1 &
pids="$!"
sleep 1
run() { env -u http_proxy -u HTTP_PROXY -u https_proxy -u HTTPS_PROXY -u no_proxy -u NO_PROXY SSL_CERT_FILE="$1" "$tmp/client" "https://127.0.0.1:$tls/"; }
got=$(run "$tmp/ca.pem")
[ "$got" = "status 200" ] || { echo "FAIL good chain: '$got'"; exit 1; }
got=$(run "$tmp/other.pem")
[ "$got" = "net.NetKind.Tls" ] || { echo "FAIL wrong CA: '$got'"; exit 1; }
echo "tls-p384-check: same"
