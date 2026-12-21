// ail-app-relay (std.app.46, ADR 1644): the host a program starts when the app host runs in
// launcher mode (Sources/Launch.swift). It connects to the socket in AIL_APP_RELAY and copies
// standard input to it and it to standard output, until either side ends. No AppKit: it never
// shows in the Dock.

import Foundation

guard let path = getenv("AIL_APP_RELAY").map({ String(cString: $0) }), !path.isEmpty else {
    fputs("ail-app-relay: AIL_APP_RELAY is not set; start the app from its bundle\n", stderr)
    exit(2)
}

let fd = socket(AF_UNIX, SOCK_STREAM, 0)
var addr = sockaddr_un()
addr.sun_family = sa_family_t(AF_UNIX)
let bytes = Array(path.utf8)
guard fd >= 0, bytes.count < MemoryLayout.size(ofValue: addr.sun_path) else {
    fputs("ail-app-relay: bad socket \(path)\n", stderr)
    exit(2)
}
withUnsafeMutableBytes(of: &addr.sun_path) { buf in
    for (i, b) in bytes.enumerated() { buf[i] = b }
    buf[bytes.count] = 0
}
let ok = withUnsafePointer(to: &addr) {
    $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(fd, $0, socklen_t(MemoryLayout<sockaddr_un>.size)) == 0 }
}
guard ok else {
    fputs("ail-app-relay: cannot connect to \(path): \(String(cString: strerror(errno)))\n", stderr)
    exit(1)
}
signal(SIGPIPE, SIG_IGN)

/// Copies `from` to `to` until `from` ends or `to` fails.
func copy(_ from: Int32, _ to: Int32) {
    var buf = [UInt8](repeating: 0, count: 65536)
    while true {
        let n = read(from, &buf, buf.count)
        if n < 0 && errno == EINTR { continue }
        if n <= 0 { return }
        var off = 0
        while off < n {
            let w = buf.withUnsafeBufferPointer { write(to, $0.baseAddress! + off, n - off) }
            if w < 0 && errno == EINTR { continue }
            if w <= 0 { return }
            off += w
        }
    }
}

// The program's lines to the host; when the program closes its end, the host sees the end of input.
Thread.detachNewThread {
    copy(0, fd)
    shutdown(fd, SHUT_WR)
}
// The host's lines to the program; when the host quits, so does the relay.
copy(fd, 1)
exit(0)
