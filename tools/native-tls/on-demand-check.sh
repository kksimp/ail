#!/usr/bin/env bash
# On-demand certificates (std.net.115-116, ADR 1512) against `openssl s_client`:
# a handshake for a name no pair covers waits while the program, told the name by
# `unknown_name`, adds a pair with `set_certs`; the client then verifies the new
# certificate for that name. A name the program never answers gets the first pair
# after the wait (the client's name check fails), and a known name never waits.
# Run from the repository root: tools/native-tls/on-demand-check.sh
set -euo pipefail
cd "$(dirname "$0")/../.."
openssl=openssl
if command -v brew > /dev/null && [ -x "$(brew --prefix openssl@3 2>/dev/null)/bin/openssl" ]; then
  openssl="$(brew --prefix openssl@3)/bin/openssl"
fi
tmp=$(mktemp -d)
pid=""
trap 'kill $pid 2>/dev/null || true; rm -rf "$tmp"' EXIT
cd "$tmp"
"$openssl" req -x509 -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout ca.key -out ca.pem \
  -subj "/CN=AIL Local CA" -days 30 -addext "basicConstraints=critical,CA:TRUE" \
  -addext "keyUsage=critical,keyCertSign,cRLSign" 2>/dev/null
for n in a b; do
  printf "subjectAltName=DNS:$n.test\nextendedKeyUsage=serverAuth\nkeyUsage=digitalSignature\nbasicConstraints=CA:FALSE\n" > "$n.cnf"
  "$openssl" req -newkey ec -pkeyopt ec_paramgen_curve:prime256v1 -nodes -keyout "$n.key" -out "$n.csr" -subj "/CN=$n.test" 2>/dev/null
  "$openssl" x509 -req -in "$n.csr" -CA ca.pem -CAkey ca.key -CAcreateserial -out "$n.pem" -days 30 -extfile "$n.cnf" 2>/dev/null
done
cd - > /dev/null
cat > "$tmp/srv.ail" <<'P'
use std.env
use std.fs
use std.net

fn pair(dir str, n str) net.TlsCert ! fs.IoError
    net.TlsCert(cert: fs.read_text("{dir}/{n}.pem")?, key: fs.read_text("{dir}/{n}.key")?)

## Answers names: `b.test` gets its pair, any other none.
fn issuer(l net.Listener, dir str) !
    while true
        got := l.unknown_name(20000)?
        name := got else return
        print("asked {name}")
        if name == "b.test"
            l.set_certs([pair(dir, "a")?, pair(dir, "b")?])?

fn serve(l net.Listener, n int) !
    for _ in 0..n
        c := l.accept()?
        c.write("hello {c.server_name()}\n")?
        c.close()

fn main() !
    dir := env.args()[0]
    l := net.listen_tls_certs("127.0.0.1:0", [pair(dir, "a")?], [])?
    l.on_demand(1500)?
    fs.write_text("{dir}/port", l.addr().split(":")[1])?
    t := spawn issuer(l, dir)
    serve(l, 3)?
    l.close()
    t.wait() else err
        return
P
./ail build "$tmp/srv.ail" -o "$tmp/srv" > /dev/null
"$tmp/srv" "$tmp" > "$tmp/srv.out" 2>&1 &
pid=$!
for _ in $(seq 200); do [ -s "$tmp/port" ] && break; sleep 0.05; done
port=$(cat "$tmp/port")
check() { # name -> "verified" or the verify error, and the server's line
  out=$(echo | "$openssl" s_client -connect "127.0.0.1:$port" -servername "$1" -verify_hostname "$1" \
    -CAfile "$tmp/ca.pem" -quiet 2>&1 || true)
  if echo "$out" | grep -q "verify error"; then v="refused"; else v="verified"; fi
  echo "$1: $v $(echo "$out" | grep '^hello' || true)"
}
res="$tmp/res"
{
  check a.test
  check b.test
  check c.test
} > "$res"
wait $pid || true
cat "$res" "$tmp/srv.out"
cat > "$tmp/want" <<'W'
a.test: verified hello a.test
b.test: verified hello b.test
c.test: refused hello c.test
asked b.test
asked c.test
W
if diff "$tmp/want" <(cat "$res" "$tmp/srv.out"); then echo "ON-DEMAND-CHECK GREEN"; else echo "ON-DEMAND-CHECK RED"; exit 1; fi
