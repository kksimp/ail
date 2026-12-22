// Launcher mode (std.app.46, ADR 1644): the host as a bundle's own executable.
//
// An app made with std.app is two processes: the AIL program and this host, which the program
// starts. Finder, the Dock and Launch Services know only the process they started, so when that is
// the program they send it the files to open (and the Dock click, and the microphone prompt's
// owner), and a program with no Cocoa can't take them. So an app bundle may name this host as its
// executable and the program in Info.plist (`AILProgram`, a path inside Contents/MacOS, and
// `AILProgramArguments`). Started that way (its standard input is not a pipe from a program), the
// host:
//   1. listens on a Unix socket only this user can reach,
//   2. starts the program with AIL_APP_HOST set to `ail-app-relay` beside it and AIL_APP_RELAY to
//      the socket, so the program's `std.app.run` starts the relay as its host,
//   3. takes the relay's connection as its standard input and output, and runs as usual.
// The relay copies bytes both ways and nothing else. Every protocol line is the same as when the
// program starts the host itself.

import AppKit
import Darwin

enum Launcher {
    /// Launcher mode, decided once at start: a window SwiftUI shows before the app has finished
    /// launching (a launch that opens a file does that) must not read standard input, which is
    /// /dev/null until the relay connects.
    static let active: Bool = programURL() != nil
    /// True while the host waits for its program's relay; the reader starts once it is connected.
    static var waiting: Bool { active && !connected }
    static var connected = false
    /// `AILSettingsMenu`: the application menu has Settings… (⌘,), sent to the app as that key.
    static let settingsMenu: Bool = Bundle.main.object(forInfoDictionaryKey: "AILSettingsMenu") as? Bool ?? false
    static var program: Process?

    /// The program the bundle names, when this host was started by Launch Services (not by a program).
    static func programURL() -> (URL, [String])? {
        if ProcessInfo.processInfo.environment["AIL_APP_NO_LAUNCH"] != nil { return nil }
        guard let rel = Bundle.main.object(forInfoDictionaryKey: "AILProgram") as? String, !rel.isEmpty,
              let exe = Bundle.main.executableURL else { return nil }
        // A program that started this host gave it a pipe; Launch Services gives /dev/null.
        var st = stat()
        if fstat(0, &st) == 0 && ((st.st_mode & S_IFMT) == S_IFIFO || (st.st_mode & S_IFMT) == S_IFSOCK) { return nil }
        let url = exe.deletingLastPathComponent().appendingPathComponent(rel)
        let args = Bundle.main.object(forInfoDictionaryKey: "AILProgramArguments") as? [String] ?? []
        return (url, args)
    }

    /// Starts the program and waits for its relay off the main thread; returns false when this is not
    /// launcher mode. `ready` runs on the main thread once the connection is standard input and output.
    static func start(ready: @escaping () -> Void) -> Bool {
        guard active, let (prog, args) = programURL() else { return false }
        guard let exe = Bundle.main.executableURL else { return false }
        let relay = exe.deletingLastPathComponent().appendingPathComponent("ail-app-relay")
        let dir = FileManager.default.temporaryDirectory // per user, mode 0700
        let sockPath = dir.appendingPathComponent("ail-app-\(getpid()).sock").path
        unlink(sockPath)
        let fd = socket(AF_UNIX, SOCK_STREAM, 0)
        guard fd >= 0, bindUnix(fd, sockPath), listen(fd, 1) == 0 else {
            fail("cannot listen on \(sockPath): \(String(cString: strerror(errno)))")
            return true
        }
        chmod(sockPath, 0o600)

        let p = Process()
        p.executableURL = prog
        p.arguments = args
        var env = ProcessInfo.processInfo.environment
        env["AIL_APP_HOST"] = relay.path
        env["AIL_APP_RELAY"] = sockPath
        // The bundle's path, so the program finds its other files (helpers, resources).
        env["AIL_APP_BUNDLE"] = Bundle.main.bundlePath
        // What `ail package` puts in the bundle (tool.package.5): the sound program and the app's files.
        let audio = exe.deletingLastPathComponent().appendingPathComponent("ail-audio-host").path
        if FileManager.default.isExecutableFile(atPath: audio) { env["AIL_AUDIO_HOST"] = audio }
        if let files = Bundle.main.resourceURL?.appendingPathComponent("files").path,
           FileManager.default.fileExists(atPath: files) { env["AIL_APP_FILES"] = files }
        p.environment = env
        p.standardInput = FileHandle.nullDevice
        // `AILProgramLog`: a file under the home folder that gets the program's standard error
        // (a Finder launch has no terminal), e.g. "Library/Logs/My App.log".
        if let log = Bundle.main.object(forInfoDictionaryKey: "AILProgramLog") as? String, !log.isEmpty {
            let url = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent(log)
            try? FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
            if !FileManager.default.fileExists(atPath: url.path) { FileManager.default.createFile(atPath: url.path, contents: nil) }
            if let h = FileHandle(forWritingAtPath: url.path) {
                h.seekToEndOfFile()
                p.standardError = h
            }
        }
        p.terminationHandler = { proc in
            // The program ended: before it connected that is a failure; after, the reader's end
            // of input quits the host as usual.
            DispatchQueue.main.async {
                if waiting { fail("\(prog.lastPathComponent) exited with status \(proc.terminationStatus) before it opened its window") }
            }
        }
        do { try p.run() } catch {
            fail("cannot start \(prog.path): \(error.localizedDescription)")
            return true
        }
        program = p

        Thread.detachNewThread {
            let conn = accept(fd, nil, nil)
            close(fd)
            unlink(sockPath)
            guard conn >= 0 else {
                DispatchQueue.main.async { fail("the program's relay never connected") }
                return
            }
            dup2(conn, 0)
            dup2(conn, 1)
            close(conn)
            DispatchQueue.main.async {
                connected = true
                ready()
            }
        }
        return true
    }

    /// Stops the program when the user quits the host first.
    static func stopProgram() {
        if let p = program, p.isRunning { p.terminate() }
    }

    private static func bindUnix(_ fd: Int32, _ path: String) -> Bool {
        var addr = sockaddr_un()
        addr.sun_family = sa_family_t(AF_UNIX)
        let bytes = Array(path.utf8)
        guard bytes.count < MemoryLayout.size(ofValue: addr.sun_path) else { return false }
        withUnsafeMutableBytes(of: &addr.sun_path) { buf in
            for (i, b) in bytes.enumerated() { buf[i] = b }
            buf[bytes.count] = 0
        }
        let len = socklen_t(MemoryLayout<sockaddr_un>.size)
        return withUnsafePointer(to: &addr) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { bind(fd, $0, len) == 0 }
        }
    }

    /// Says what went wrong in an alert (a Finder launch has no terminal) and quits.
    static func fail(_ message: String) {
        FileHandle.standardError.write("AIL App Host: \(message)\n".data(using: .utf8)!)
        let a = NSAlert()
        a.messageText = "\(Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? "The app") could not start"
        a.informativeText = message
        a.runModal()
        NSApp.terminate(nil)
    }
}
