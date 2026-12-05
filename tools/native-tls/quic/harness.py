# Used by tools/native-tls/quic-check.sh (std.net.105-107, ADR 1505).
# Drives the AIL QUIC TLS server (srv) with aioquic's TLS client over CRYPTO bytes, and checks that
# both sides derive the same traffic secrets for each level and agree ALPN, SNI and transport parameters.
import subprocess, sys
from aioquic import tls
from aioquic.buffer import Buffer

srv, certdir = sys.argv[1], sys.argv[2]
suites = sys.argv[3] if len(sys.argv) > 3 else ""
client_suites = [getattr(tls.CipherSuite, s) for s in sys.argv[4].split(",")] if len(sys.argv) > 4 and sys.argv[4] else None
mode = sys.argv[5] if len(sys.argv) > 5 else ""
args = [srv, f"{certdir}/a.pem", f"{certdir}/a.key"] + ([suites] if suites else [])
p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

alpn = None if mode == "noalpn" else (["h2"] if mode == "badalpn" else ["h3"])
ctx = tls.Context(is_client=True, alpn_protocols=alpn, cafile=f"{certdir}/ca.pem",
                  server_name="a.test", cipher_suites=client_suites)
if mode == "hrr":
    # Key shares for P-256 and X448 only: the server asks again for X25519.
    ctx._supported_groups = [tls.Group.SECP256R1, tls.Group.X448, tls.Group.X25519]
if mode != "noparams":
    ctx.handshake_extensions = [(tls.ExtensionType.QUIC_TRANSPORT_PARAMETERS, bytes.fromhex("0f0400010203"))]
mine = {}
ctx.update_traffic_key_cb = lambda d, e, c, s: mine.__setitem__((e.value, "w" if d == tls.Direction.ENCRYPT else "r"), s.hex())
bufs = {e: Buffer(capacity=65536) for e in tls.Epoch}
ctx.handle_message(b"", bufs)

theirs, done = {}, None
def pump():
    sent = False
    for e in tls.Epoch:
        data = bufs[e].data
        if data:
            bufs[e].seek(0); bufs[e] = Buffer(capacity=65536)
            p.stdin.write(f"{e.value} {data.hex()}\n"); p.stdin.flush(); sent = True
            read()
    return sent
def read():
    global done
    while True:
        line = p.stdout.readline().strip()
        if not line or line == "ok":
            return
        w = line.split(" ")
        if w[0] == "error":
            print(line); sys.exit(0)
        if w[0] == "send":
            ctx.handle_message(bytes.fromhex(w[2]), bufs)
        elif w[0] == "secret":
            # The server's write secret is the client's read secret.
            theirs[(int(w[1]), "r" if w[2] == "w" else "w")] = w[3]
        elif w[0] == "done":
            done = line
for _ in range(10):
    if not pump():
        break
p.stdin.close(); p.wait()
print("client state", ctx.state.name)
print("suite", ctx.key_schedule.cipher_suite.name if ctx.key_schedule else None)
print("alpn", ctx.alpn_negotiated)
peer = dict(ctx.received_extensions or [])
print("server params", peer.get(tls.ExtensionType.QUIC_TRANSPORT_PARAMETERS, b"").hex())
for k in sorted(set(mine) | set(theirs)):
    print("secret", k, "match" if mine.get(k) == theirs.get(k) else f"DIFFER {mine.get(k)} {theirs.get(k)}")
print(done)
