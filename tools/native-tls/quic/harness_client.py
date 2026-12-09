# Used by tools/native-tls/quic-check.sh (std.net.122-124, ADR 1554).
# Drives the AIL QUIC TLS client (cli) against aioquic's TLS server over CRYPTO bytes, and checks that both
# sides derive the same traffic secrets for each level and agree ALPN and transport parameters.
import subprocess, sys
from aioquic import tls
from aioquic.buffer import Buffer
from cryptography import x509
from cryptography.hazmat.primitives import serialization

cli, certdir = sys.argv[1], sys.argv[2]
suites = sys.argv[3] if len(sys.argv) > 3 else ""
mode = sys.argv[4] if len(sys.argv) > 4 else ""
ca = "" if mode == "noverify" else f"{certdir}/ca.pem"
name = "b.test" if mode == "badname" else "a.test"
p = subprocess.Popen([cli, ca, name], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

alpn = ["h2"] if mode == "badalpn" else ["h3"]
ctx = tls.Context(is_client=False, alpn_protocols=alpn,
                  cipher_suites=[getattr(tls.CipherSuite, s) for s in suites.split(",")] if suites else None)
ctx.certificate = x509.load_pem_x509_certificate(open(f"{certdir}/a.pem", "rb").read())
ctx.certificate_private_key = serialization.load_pem_private_key(open(f"{certdir}/a.key", "rb").read(), None)
if mode == "hrr":
    # P-256 first: the client's X25519 share is not taken, so the server asks again.
    ctx._supported_groups = [tls.Group.SECP256R1]
if mode != "noparams":
    ctx.handshake_extensions = [(tls.ExtensionType.QUIC_TRANSPORT_PARAMETERS, bytes.fromhex("0f0400010203"))]
mine = {}
ctx.update_traffic_key_cb = lambda d, e, c, s: mine.__setitem__((e.value, "w" if d == tls.Direction.ENCRYPT else "r"), s.hex())
bufs = {e: Buffer(capacity=65536) for e in tls.Epoch}
theirs, done, error = {}, None, None

def read():
    global done, error
    fed = False
    while True:
        line = p.stdout.readline().strip()
        if not line or line == "ok":
            return fed
        w = line.split(" ")
        if w[0] == "error":
            error = line
            return fed
        if w[0] == "send":
            try:
                ctx.handle_message(bytes.fromhex(w[2]), bufs)
            except tls.Alert as a:
                print("server alert", type(a).__name__, a)
                return False
            fed = True
        elif w[0] == "secret":
            # The client's write secret is the server's read secret.
            theirs[(int(w[1]), "r" if w[2] == "w" else "w")] = w[3]
        elif w[0] == "done":
            done = line

def pump():
    # One level's bytes at a time, lowest first: an answer to them (after a HelloRetryRequest, a new
    # ClientHello whose ServerHello is at level 0 again) is sent before any higher level's bytes.
    for e in tls.Epoch:
        data = bufs[e].data
        if data:
            bufs[e] = Buffer(capacity=65536)
            p.stdin.write(f"{e.value} {data.hex()}\n"); p.stdin.flush()
            read()
            return not error
    return False

if read():
    for _ in range(20):
        if error or not pump():
            break
p.stdin.close(); p.wait()
if error:
    print(error)
print("server state", ctx.state.name)
print("suite", ctx.key_schedule.cipher_suite.name if ctx.key_schedule else None)
print("alpn", ctx.alpn_negotiated)
peer = dict(ctx.received_extensions or [])
print("client params", peer.get(tls.ExtensionType.QUIC_TRANSPORT_PARAMETERS, b"").hex())
for k in sorted(set(mine) | set(theirs)):
    print("secret", k, "match" if mine.get(k) == theirs.get(k) else f"DIFFER {mine.get(k)} {theirs.get(k)}")
print(done)
