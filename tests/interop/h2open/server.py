#!/usr/bin/env python3
"""A real HTTP/2 server (the `h2` library, asyncio, TLS with ALPN h2) for the std.net.90 interop check.

Usage: server.py CERT KEY PORT STATSFILE. Routes (all GET):
  /big?n=N        N bytes: byte i is i % 251, sent in DATA frames as flow control allows
  /slow?n=N&ms=M  N bytes in 1000-byte pieces, M milliseconds apart (first piece at once)
  /small          the text "small"
  /redirect       302 to /small
  /nothing        204, no body
  /hold           headers, then 70000 bytes, then nothing for 3 s (a stalled body)
STATSFILE gets one line per event: `conn N`, `stream N path`, `reset N`, `end N`.
"""
import asyncio, ssl, sys, urllib.parse
import h2.config, h2.connection, h2.events, h2.exceptions

CERT, KEY, PORT, STATS = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
conns = 0

def log(line):
    with open(STATS, "a") as f:
        f.write(line + "\n")

def piece(i, n):
    return bytes((j % 251) for j in range(i, i + n))

class Conn(asyncio.Protocol):
    def __init__(self):
        global conns
        conns += 1
        self.id = conns
        self.h2 = h2.connection.H2Connection(h2.config.H2Configuration(client_side=False))
        self.tasks = {}
        self.waiters = {}

    def connection_made(self, t):
        self.t = t
        log("conn %d" % self.id)
        self.h2.initiate_connection()
        self.flush()

    def flush(self):
        d = self.h2.data_to_send()
        if d:
            self.t.write(d)

    def data_received(self, data):
        try:
            events = self.h2.receive_data(data)
        except h2.exceptions.ProtocolError as e:
            log("protocol-error %s" % e)
            self.t.close()
            return
        for ev in events:
            if isinstance(ev, h2.events.RequestReceived):
                hd = dict((k.decode(), v.decode()) for k, v in ev.headers)
                log("stream %d %s" % (ev.stream_id, hd[":path"]))
                self.tasks[ev.stream_id] = asyncio.ensure_future(self.serve(ev.stream_id, hd[":path"]))
            elif isinstance(ev, h2.events.WindowUpdated):
                for k in list(self.waiters):
                    for w in self.waiters.pop(k):
                        if not w.done():
                            w.set_result(None)
            elif isinstance(ev, h2.events.StreamReset):
                log("reset %d" % ev.stream_id)
                tk = self.tasks.pop(ev.stream_id, None)
                if tk:
                    tk.cancel()
        self.flush()

    async def send(self, sid, data, end=False):
        while data:
            try:
                room = self.h2.local_flow_control_window(sid)
            except h2.exceptions.StreamClosedError:
                return
            n = min(room, self.h2.max_outbound_frame_size, len(data))
            if n <= 0:
                f = asyncio.get_event_loop().create_future()
                self.waiters.setdefault(sid, []).append(f)
                await f
                continue
            self.h2.send_data(sid, data[:n], end_stream=end and n == len(data))
            data = data[n:]
            self.flush()
        if end and not data:
            try:
                self.h2.end_stream(sid)
            except h2.exceptions.StreamClosedError:
                pass
            self.flush()

    async def serve(self, sid, path):
        u = urllib.parse.urlparse(path)
        q = urllib.parse.parse_qs(u.query)
        n = int(q.get("n", ["0"])[0])
        hs = lambda st, extra=(): [(":status", str(st)), ("server", "h2open")] + list(extra)
        try:
            if u.path == "/big":
                self.h2.send_headers(sid, hs(200, [("content-length", str(n))]))
                self.flush()
                i = 0
                if n == 0:
                    self.h2.end_stream(sid)
                    self.flush()
                while i < n:
                    k = min(65536, n - i)
                    await self.send(sid, piece(i, k), end=i + k == n)
                    i += k
            elif u.path == "/slow":
                ms = int(q.get("ms", ["100"])[0])
                self.h2.send_headers(sid, hs(200))
                self.flush()
                i = 0
                while i < n:
                    k = min(1000, n - i)
                    await self.send(sid, piece(i, k), end=i + k == n)
                    i += k
                    if i < n:
                        await asyncio.sleep(ms / 1000)
            elif u.path == "/small":
                self.h2.send_headers(sid, hs(200, [("content-length", "5")]))
                await self.send(sid, b"small", end=True)
            elif u.path == "/redirect":
                self.h2.send_headers(sid, hs(302, [("location", "/small")]), end_stream=True)
                self.flush()
            elif u.path == "/nothing":
                self.h2.send_headers(sid, hs(204), end_stream=True)
                self.flush()
            elif u.path == "/hold":
                self.h2.send_headers(sid, hs(200))
                self.flush()
                await self.send(sid, piece(0, 70000))
                await asyncio.sleep(3)
                await self.send(sid, b"", end=True)
            else:
                self.h2.send_headers(sid, hs(404), end_stream=True)
                self.flush()
            log("end %d" % sid)
        except asyncio.CancelledError:
            pass
        except Exception as e:
            log("error %s" % e)

    def connection_lost(self, exc):
        log("lost %d %r" % (self.id, exc))

async def main():
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(CERT, KEY)
    ctx.set_alpn_protocols(["h2"])
    srv = await asyncio.get_event_loop().create_server(Conn, "127.0.0.1", PORT, ssl=ctx)
    log("ready")
    await srv.serve_forever()

asyncio.run(main())
