#!/usr/bin/env bash
# Deferred server handshakes after a PROXY protocol header (`defer_handshake`, `handshake`, std.net.120-121,
# ADR 1553) against Python's ssl client: PROXY v1 and v2, the header and the ClientHello in one write (the
# server's read takes the start of the handshake, handed back as `rest`) or apart, TLS 1.3 and TLS 1.2, and a
# broken ClientHello after the header. Run from the repository root: tools/native-tls/proxy-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
srv_pid=""
trap '[ -n "$srv_pid" ] && kill "$srv_pid" 2>/dev/null; rm -rf "$tmp"' EXIT
(
  cd "$tmp"
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
  printf "subjectAltName=DNS:a.test\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > a.cnf
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout a.key -out a.csr -subj "/CN=a" 2>/dev/null
  openssl x509 -req -in a.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out a.pem -days 30 -extfile a.cnf 2>/dev/null
)
./ail build tools/native-tls/proxy/srv.ail -o "$tmp/srv" > /dev/null
"$tmp/srv" "$tmp/a.pem" "$tmp/a.key" tls12 "$tmp/port" > "$tmp/srv.out" 2>&1 &
srv_pid=$!
for _ in $(seq 100); do [ -s "$tmp/port" ] && break; sleep 0.1; done
port=$(cat "$tmp/port")
fails=0
check() { # name expected-pattern client-args...
  local name=$1 pat=$2; shift 2
  out=$(timeout 30 python3 -I tools/native-tls/proxy/client.py "$port" "$tmp/ca.pem" "$@" 2>&1 || true)
  if echo "$out" | grep -q -- "$pat"; then echo "ok   $name"; else echo "FAIL $name: $out"; fails=$((fails+1)); fi
}
for v in v1 v2; do
  check "$v together tls13" "^ok $v rest=[1-9][0-9]* alpn=h2 sni=a.test 1.3 hi | TLSv1.3 h2" "$v" together tls13
  check "$v split tls13" "^ok $v rest=0 alpn=h2 sni=a.test 1.3 hi | TLSv1.3 h2" "$v" split tls13
  check "$v together tls12" "^ok $v rest=[1-9][0-9]* alpn=h2 sni=a.test 1.2 hi | TLSv1.2 h2" "$v" together tls12
done
check "v1 garbage" "alert\|closed during" v1 garbage tls13
check "quit" "^ok v1" v1 together tls13 quit
timeout 30 tail --pid="$srv_pid" -f /dev/null || true
srv_pid=""
grep -q "^handshake net.NetKind.Tls" "$tmp/srv.out" || { echo "FAIL server: no tls failure for the garbage"; cat "$tmp/srv.out"; fails=$((fails+1)); }
[ "$fails" = 0 ] && echo "proxy-check: all passed" || { echo "proxy-check: $fails failed"; exit 1; }
