// The macOS audio host's input as a process of its own (spec std.audio.15, kksimp/ail#3169). A call into CoreAudio that
// opens the input can wait without end, and may hold a lock the next open or the output needs; a process can be
// stopped, a stuck call can't. So the host starts itself again with `--input` for every input it opens and passes the
// requests on. That process says `allowed` once the app may record, then answers as the host does.

import Darwin
import Foundation

final class Mic {
    /// The input `open_input` opened, and the one of `rec`: a recording does not end the open input.
    static let input = Mic(), once = Mic()

    /// The line between the question to the person and the opening of the input.
    static let allowed = "allowed"
    /// Seconds the input may take to start once it is allowed, and to answer after that.
    static let startSeconds = 10.0

    static let isInput = CommandLine.arguments.contains("--input")
    /// Whether input requests go to another process: not on the silent device, and not in that process.
    static let elsewhere = !nullMode && !isInput

    private var process: Process?
    private var requests: Pipe?
    private var lines: Lines?

    /// Starts an input process and gives it `line`, `open_input` or `rec`; its answer, or an `error` in time.
    /// `seconds` is how long it records before it answers.
    func open(_ line: String, seconds: Double) -> String {
        stop()
        let p = Process()
        let to = Pipe(), from = Pipe()
        p.executableURL = URL(fileURLWithPath: Mic.program())
        p.arguments = ["--input"]
        p.standardInput = to
        p.standardOutput = from
        do { try p.run() } catch { return "error cannot start the input: \(error.localizedDescription)" }
        process = p
        requests = to
        lines = Lines(from.fileHandleForReading)
        guard lines?.next(within: Mic.startSeconds) == "ready" else { return failed("the input process did not start") }
        send(line)
        guard let first = lines?.next(within: accessSeconds + Mic.startSeconds) else {
            return failed("macOS did not say whether this app may record")
        }
        if first != Mic.allowed {
            stop()
            return first
        }
        guard let answer = lines?.next(within: seconds + Mic.startSeconds) else {
            return failed("the input did not start in \(Int(Mic.startSeconds)) seconds")
        }
        if answer.hasPrefix("error") { stop() }
        return answer
    }

    /// The input process's answer to `line`, `read` or `close_input`.
    func ask(_ line: String) -> String {
        if process == nil { return "error no input open" }
        send(line)
        return lines?.next(within: Mic.startSeconds) ?? failed("the input stopped answering")
    }

    func stop() {
        if let p = process, p.isRunning { kill(p.processIdentifier, SIGKILL) }
        process = nil
        requests = nil
        lines = nil
    }

    private func failed(_ why: String) -> String {
        let died = lines?.isOver ?? false
        stop()
        return died ? "error the input process ended by itself" : "error \(why)"
    }

    private func send(_ line: String) {
        try? requests?.fileHandleForWriting.write(contentsOf: Data((line + "\n").utf8))
    }

    /// This program's own file. Not `Bundle.main.executableURL`: inside an app bundle that is the app's program.
    private static func program() -> String {
        var size: UInt32 = 4096
        var path = [CChar](repeating: 0, count: Int(size))
        return _NSGetExecutablePath(&path, &size) == 0 ? String(cString: path) : CommandLine.arguments[0]
    }

    /// In the input process: ends it when the host is gone, even while a call into the system is stuck.
    static func watchHost() {
        let host = getppid()
        Thread.detachNewThread {
            while getppid() == host { sleep(1) }
            exit(0)
        }
    }
}

/// The lines another process writes, each waited for at most a given time.
final class Lines {
    private let lock = NSCondition()
    private var waiting: [String] = []
    private var ended = false

    init(_ file: FileHandle) {
        Thread.detachNewThread { [self] in
            var rest = Data()
            while true {
                let more = file.availableData
                if more.isEmpty { break }
                // Only the new part is searched: a minute of sound is one line of many megabytes.
                var from = more.startIndex
                while let end = more[from...].firstIndex(of: 10) {
                    rest.append(more[from..<end])
                    from = more.index(after: end)
                    let line = String(decoding: rest, as: UTF8.self)
                    rest = Data()
                    lock.lock()
                    waiting.append(line)
                    lock.signal()
                    lock.unlock()
                }
                rest.append(more[from...])
            }
            lock.lock()
            ended = true
            lock.broadcast()
            lock.unlock()
        }
    }

    var isOver: Bool {
        lock.lock()
        defer { lock.unlock() }
        return ended
    }

    /// The next line; nil when the time is up or the process has ended.
    func next(within seconds: Double) -> String? {
        let until = Date(timeIntervalSinceNow: seconds)
        lock.lock()
        defer { lock.unlock() }
        while waiting.isEmpty && !ended {
            if !lock.wait(until: until) { break }
        }
        return waiting.isEmpty ? nil : waiting.removeFirst()
    }
}
