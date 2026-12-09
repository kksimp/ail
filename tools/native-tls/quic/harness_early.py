# Used by tools/native-tls/quic-check.sh (std.net.125-127, ADR 1555).
# aioquic's TLS client against the AIL QUIC server on one listener: a full handshake that gets a ticket,
# then handshakes that resume with it and offer 0-RTT. Prints one line per handshake.
import subprocess, sys
from aioquic import tls
from aioquic.buffer import Buffer

srv, certdir = sys.argv[1], sys.argv[2]
p = subprocess.Popen([srv, f"{certdir}/a.pem", f"{certdir}/a.key"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

def lines():
    out = []
    while True:
        line = p.stdout.readline().strip()
        if not line or line == "ok":
            return out
        out.append(line)

def handshake(name, allow, data, ticket):
    p.stdin.write(f"new {allow} {data}\n"); p.stdin.flush(); lines()
    tickets = []
    ctx = tls.Context(is_client=True, alpn_protocols=["h3"], cafile=f"{certdir}/ca.pem", server_name="a.test")
    ctx.handshake_extensions = [(tls.ExtensionType.QUIC_TRANSPORT_PARAMETERS, bytes.fromhex("0f0400010203"))]
    ctx.session_ticket = ticket
    ctx.new_session_ticket_cb = tickets.append
    mine = {}
    ctx.update_traffic_key_cb = lambda d, e, c, s: mine.__setitem__((e.value, "w" if d == tls.Direction.ENCRYPT else "r"), s.hex())
    bufs = {e: Buffer(capacity=65536) for e in tls.Epoch}
    ctx.handle_message(b"", bufs)
    theirs, done, error = {}, "", ""
    for _ in range(20):
        sent = False
        for e in tls.Epoch:
            d = bufs[e].data
            if d:
                bufs[e] = Buffer(capacity=65536)
                p.stdin.write(f"{e.value} {d.hex()}\n"); p.stdin.flush(); sent = True
                for line in lines():
                    w = line.split(" ")
                    if w[0] == "send":
                        ctx.handle_message(bytes.fromhex(w[2]), bufs)
                    elif w[0] == "secret":
                        theirs[(int(w[1]), "r" if w[2] == "w" else "w")] = w[3]
                    elif w[0] == "done":
                        done = line
                    elif w[0] == "error":
                        error = line
                break
        if not sent:
            break
    # Levels 2 and 3; the 0-RTT secret (level 1) is checked on its own.
    keys = sorted(k for k in set(mine) | set(theirs) if k[0] != 1)
    match = all(mine.get(k) == theirs.get(k) for k in keys)
    early_key = (1, "w") in mine and mine.get((1, "w")) == theirs.get((1, "w"))
    print(f"{name}: client={ctx.state.name} {done} {error} offered={ctx._early_data_offered} "
          f"accepted={ctx.early_data_accepted} early_secret_match={early_key} secrets={'match' if match else 'DIFFER'} "
          f"tickets={len(tickets)} max_early={tickets[0].max_early_data_size if tickets else None}")
    return tickets[0] if tickets else None

t = handshake("full", 1, "c0ffee", None)
handshake("resume 0-rtt", 1, "-", t)
handshake("replay", 1, "-", t)
t2 = handshake("full, no early", 0, "-", None)
handshake("resume, ticket without early", 1, "-", t2)
t3 = handshake("full again", 1, "-", None)
handshake("resume, early not allowed now", 0, "-", t3)
p.stdin.close(); p.wait()
