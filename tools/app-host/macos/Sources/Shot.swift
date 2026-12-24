// The initial window size (std.app.35, ADR 1405) and the test screenshot
// (`AIL_APP_SHOT`, kksimp/ail#1752).

import AppKit
import SwiftUI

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
    /// The content size the window was given (std.app.35); edge mode's own window takes it too (kksimp/ail#2229).
    static var given: (Int, Int)?

    /// The size for a window the host opens itself.
    static var initial: (Int, Int) { env ?? (1000, 720) }

    /// The window last given the app's wish for full screen.
    static weak var shaped: NSWindow?
    static var full = false

    /// std.app.55 and std.app.56. Full screen is acted on when the app's wish changes, or the window does.
    static func shape(_ least: (Int, Int)?, _ on: Bool) {
        guard let win = Edge.window(nil) else { return }
        if let (w, h) = least { win.contentMinSize = NSSize(width: w, height: h) }
        if on == full && win === shaped { return }
        let asked = on != full || on
        full = on
        shaped = win
        win.collectionBehavior.insert(.fullScreenPrimary)
        if asked && win.styleMask.contains(.fullScreen) != on { win.toggleFullScreen(nil) }
    }

    /// Called once the first view has arrived: size the window by AIL_APP_SIZE, else the app's request.
    /// While AIL_APP_SHOT is set the default is set too, so a screenshot never depends on a frame macOS saved.
    static func applyRequest() {
        if applied { return }
        applied = true
        var want = env ?? requested
        if want == nil, !(ProcessInfo.processInfo.environment["AIL_APP_SHOT"] ?? "").isEmpty { want = initial }
        guard let (w, h) = want, w >= 320, h >= 200, w <= 16384, h <= 16384 else { return }
        given = (w, h)
        resize(w, h, tries: 20)
    }

    /// Gives a window the size asked for, if there was one: edge mode's own window replaces SwiftUI's.
    static func keep(_ win: NSWindow) {
        if let (w, h) = given { win.setContentSize(NSSize(width: w, height: h)) }
    }

    /// The hosting view inside a plain container view: the window is the size asked for, and the tree fills it.
    /// As the window's own content view, the hosting view sized the window on every layout; in edge mode it
    /// added the title bar's height each time, so the window grew 32 points per layout until it filled the
    /// screen's height (kksimp/ail#2229). Its sizing options are off too, so no constraint reaches the window.
    static func contained(_ hosting: NSView) -> NSView {
        if #available(macOS 13.0, *), let h = hosting as? NSHostingView<Root> { h.sizingOptions = [] }
        let box = NSView(frame: hosting.frame)
        hosting.frame = box.bounds
        hosting.autoresizingMask = [.width, .height]
        box.autoresizingMask = [.width, .height]
        box.addSubview(hosting)
        return box
    }

    /// macOS may restore a saved frame over `defaultSize`, so the size is set on the window itself; the window
    /// may not exist yet, so ask again on the next turn.
    private static func resize(_ w: Int, _ h: Int, tries: Int) {
        if let win = Edge.window(nil) {
            win.isRestorable = false
            win.setFrameAutosaveName("")
            win.setContentSize(NSSize(width: w, height: h))
        } else if tries > 0 {
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) { resize(w, h, tries: tries - 1) }
        }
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
