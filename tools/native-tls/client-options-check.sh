#!/usr/bin/env bash
# TLS client options (std.net.112-113, ADR 1510) against `openssl s_server`:
# custom roots, the system roots refusing a private CA, verification off, a server
# name other than the host dialled (and the name check without it), ALPN, and a
# client certificate (ECDSA P-256 and RSA) that a server requiring one accepts.
# Run from anywhere: tools/native-tls/client-options-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
tmp=$(mktemp -d)
sp=""
trap 'kill $sp 2>/dev/null || true; rm -rf "$tmp"' EXIT
(cd "$tmp" &&
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
    -subj "/CN=AIL Test CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
    -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout leaf.key -out leaf.csr -subj "/CN=localhost" 2>/dev/null &&
  printf "subjectAltName=DNS:localhost\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > ext.cnf &&
  openssl x509 -req -in leaf.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out leaf.pem -days 30 -extfile ext.cnf 2>/dev/null &&
  printf "extendedKeyUsage=clientAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > cext.cnf &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ec.key -out ec.csr -subj "/CN=ec client" 2>/dev/null &&
  openssl x509 -req -in ec.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out ec.pem -days 30 -extfile cext.cnf 2>/dev/null &&
  openssl req -newkey rsa:2048 -nodes -keyout rsa.key -out rsa.csr -subj "/CN=rsa client" 2>/dev/null &&
  openssl x509 -req -in rsa.csr -CA ca.pem -CAkey ca.key -CAcreateserial -out rsa.pem -days 30 -extfile cext.cnf 2>/dev/null)
cat > "$tmp/t.ail" <<'P'
use std.fs
use std.net

## args: mode port [roots] [cert key]
fn main() !
    a := env.args()
    mode := a[0]
    port := a[1].to_int() else 0
    mut o := net.tls_options()
    if a.len() > 2
        o.roots = fs.read_text(a[2])?
    if mode == "noverify"
        o.verify = false
    if mode == "name"
        o.server_name = "localhost"
    if mode == "client"
        o.client = net.TlsCert(cert: fs.read_text(a[3])?, key: fs.read_text(a[4])?)
    if mode == "alpn"
        o.alpn = ["foo", "h2"]
    host := if mode == "name" or mode == "ip" then "127.0.0.1" else "localhost"
    c := net.connect_tls_with(host, port, 3000, o) else err
        print("{mode}: {err.kind}")
        return
    c.write("ping\n")?
    got := c.read_line() else err
        print("{mode}: read {err.kind}")
        return
    print("{mode}: ok alpn=[{c.alpn()}] got={got else "-"}")
    c.close()
P
./ail build "$tmp/t.ail" -o "$tmp/t" >/dev/null
port=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')
serve() {
  [ -n "$sp" ] && kill "$sp" 2>/dev/null && wait "$sp" 2>/dev/null || true
  openssl s_server -accept "$port" -cert "$tmp/leaf.pem" -key "$tmp/leaf.key" -rev -quiet "$@" > "$tmp/s.log" 2>&1 &
  sp=$!
  for _ in $(seq 100); do
    python3 -c "import socket; socket.create_connection(('127.0.0.1', $port)).close()" 2>/dev/null && return
    sleep 0.05
  done
}
out="$tmp/out"
: > "$out"
serve
{ "$tmp/t" roots "$port" "$tmp/ca.pem"; } >> "$out"
serve
{ "$tmp/t" system "$port"; } >> "$out"
serve
{ "$tmp/t" noverify "$port"; } >> "$out"
serve
{ "$tmp/t" name "$port" "$tmp/ca.pem"; } >> "$out"
serve
{ "$tmp/t" ip "$port" "$tmp/ca.pem"; } >> "$out"
serve -alpn h2
{ "$tmp/t" alpn "$port" "$tmp/ca.pem"; } >> "$out"
serve -Verify 1 -CAfile "$tmp/ca.pem"
{ "$tmp/t" client "$port" "$tmp/ca.pem" "$tmp/ec.pem" "$tmp/ec.key"; } >> "$out"
serve -Verify 1 -CAfile "$tmp/ca.pem"
{ "$tmp/t" client "$port" "$tmp/ca.pem" "$tmp/rsa.pem" "$tmp/rsa.key"; } >> "$out"
serve -Verify 1 -CAfile "$tmp/ca.pem"
{ "$tmp/t" roots "$port" "$tmp/ca.pem"; } >> "$out"
cat "$out"
cat > "$tmp/want" <<'W'
roots: ok alpn=[] got=gnip
system: net.NetKind.Tls
noverify: ok alpn=[] got=gnip
name: ok alpn=[] got=gnip
ip: net.NetKind.Tls
alpn: ok alpn=[h2] got=gnip
client: ok alpn=[] got=gnip
client: ok alpn=[] got=gnip
roots: read net.NetKind.Tls
W
if diff "$tmp/want" "$out"; then echo "CLIENT-OPTIONS-CHECK GREEN"; else echo "CLIENT-OPTIONS-CHECK RED"; exit 1; fi
