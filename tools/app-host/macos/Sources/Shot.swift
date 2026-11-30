// The initial window size (std.app.35, ADR 1405) and the test screenshot
// (`AIL_APP_SHOT`, kksimp/ail#1752).

import AppKit

/// `AIL_APP_SIZE=WxH` (points) beats the app's own request, which is read from the first `view` line only.
enum WindowSize {
    static let env: (Int, Int)? = {
        guard let t = ProcessInfo.processInfo.environment["AIL_APP_SIZE"], !t.isEmpty else { return nil }
        let p = t.split(separator: "x")
        if p.count == 2, let w = Int(p[0]), let h = Int(p[1]), w >= 320, h >= 200, w <= 16384, h <= 16384 { return (w, h) }
        FileHandle.standardError.write("AIL App Host: AIL_APP_SIZE must be WIDTHxHEIGHT, at least 320x200; using 1000x720\n".data(using: .utf8)!)
        return nil
    }()
    /// The size the first `view` line asked for.
    static var requested: (Int, Int)?
    static var applied = false

    /// The size for a window the host opens itself.
    static var initial: (Int, Int) { env ?? (1000, 720) }

    /// Called once the first view has arrived: resize the window to the app's request.
    static func applyRequest() {
        if applied { return }
        applied = true
        // AIL_APP_SIZE wins; set it on the window too, because macOS may restore a saved frame over `defaultSize`.
        let want = env ?? requested
        guard let (w, h) = want, w >= 320, h >= 200, w <= 16384, h <= 16384 else { return }
        Edge.window(nil)?.setContentSize(NSSize(width: w, height: h))
    }
}

/// `AIL_APP_SHOT=FILE.png`: 400 ms after the last view line the window's content is written to FILE;
/// with `AIL_APP_SHOT_EXIT=1` the host then exits.
enum Shot {
    static var pending: DispatchWorkItem?

    static func arm() {
        guard let path = ProcessInfo.processInfo.environment["AIL_APP_SHOT"], !path.isEmpty else { return }
        pending?.cancel()
        let item = DispatchWorkItem { write(path) }
        pending = item
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.4, execute: item)
    }

    static func write(_ path: String) {
        var ok = false
        if let view = Edge.window(nil)?.contentView, let rep = view.bitmapImageRepForCachingDisplay(in: view.bounds) {
            view.cacheDisplay(in: view.bounds, to: rep)
            if let png = rep.representation(using: .png, properties: [:]) {
                ok = (try? png.write(to: URL(fileURLWithPath: path))) != nil
            }
        }
        if !ok { FileHandle.standardError.write("AIL App Host: cannot write \(path)\n".data(using: .utf8)!) }
        if !ok || ProcessInfo.processInfo.environment["AIL_APP_SHOT_EXIT"] == "1" { NSApp.terminate(nil) }
    }
}
