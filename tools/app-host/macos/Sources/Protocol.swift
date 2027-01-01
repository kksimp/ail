// The std.app host's side of the protocol (spec std.app.7-10, ADR 0838):
// newline-delimited JSON. Views arrive on standard input; events leave on
// standard output. The first line each way carries "v": 1.

import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// A drawing step of a canvas (std.app.3).
enum Op {
    case str(x: Double, y: Double, text: String, font: String, size: Double, fg: Int, bold: Bool, italic: Bool, underline: Bool, spacing: Double, weight: Int, variations: String, features: String)
    case fill(x: Double, y: Double, w: Double, h: Double, color: Int)
    case stroke(x1: Double, y1: Double, x2: Double, y2: Double, color: Int, width: Double)
    case pic(x: Double, y: Double, w: Double, h: Double, src: String)
    case bitmap(x: Double, y: Double, w: Double, h: Double, id: String)
    case shade(x: Double, y: Double, w: Double, h: Double, color: Int, alpha: Double)
    case round(x: Double, y: Double, w: Double, h: Double, r: Double, color: Int, alpha: Double, stroke: Double)
    case poly(points: [Double], color: Int, alpha: Double)
    case line(points: [Double], color: Int, width: Double)
    case font
    /// `radii` are the corner radii tl, tr, br, bl (std.app.37); empty or all 0 is a rectangle.
    case clip(x: Double, y: Double, w: Double, h: Double, radii: [Double])
    case unclip
    /// std.app.41: the pointer's shape over a rectangle, a CSS `cursor` name; draws nothing.
    case cursor(x: Double, y: Double, w: Double, h: Double, shape: String)
    /// std.app.42: a tooltip over a rectangle; draws nothing.
    case tip(x: Double, y: Double, w: Double, h: Double, text: String)
    /// std.app.44: where the canvas's text caret is; makes the canvas a text field. Draws nothing.
    case caret(x: Double, y: Double, h: Double)
}

/// A node of the view tree (std.app.2), with its path in the tree as identity.
indirect enum Node {
    case label(String)
    case button(id: String, label: String)
    case field(id: String, value: String, hint: String)
    case toggle(id: String, label: String, on: Bool)
    case column([Node])
    case row([Node])
    case spacer
    case canvas(id: String, w: Double, h: Double, ops: [Op])
}

private func num(_ d: [String: Any], _ k: String) -> Double { (d[k] as? NSNumber)?.doubleValue ?? 0 }
private func int(_ d: [String: Any], _ k: String) -> Int { (d[k] as? NSNumber)?.intValue ?? 0 }
private func points(_ d: [String: Any]) -> [Double] { (d["points"] as? [Any] ?? []).map { ($0 as? NSNumber)?.doubleValue ?? 0 } }
private func text(_ d: [String: Any], _ k: String) -> String { d[k] as? String ?? "" }
private func flag(_ d: [String: Any], _ k: String) -> Bool { (d[k] as? NSNumber)?.boolValue ?? false }

/// Reads a node from the derived JSON of `std.app.Node`: `{"kind": "Label", "text": ...}`.
func decodeNode(_ any: Any?) -> Node {
    guard let d = any as? [String: Any] else { return .label("?") }
    switch text(d, "kind") {
    case "Label": return .label(text(d, "text"))
    case "Button": return .button(id: text(d, "id"), label: text(d, "caption"))
    case "Field": return .field(id: text(d, "id"), value: text(d, "value"), hint: text(d, "hint"))
    case "Toggle": return .toggle(id: text(d, "id"), label: text(d, "caption"), on: flag(d, "on"))
    case "Column": return .column((d["kids"] as? [Any] ?? []).map(decodeNode))
    case "Row": return .row((d["kids"] as? [Any] ?? []).map(decodeNode))
    case "Spacer": return .spacer
    case "Canvas":
        return .canvas(id: text(d, "id"), w: num(d, "w"), h: num(d, "h"), ops: (d["ops"] as? [Any] ?? []).compactMap(decodeOp))
    case let k: return .label("unknown node \(k)")
    }
}

func decodeOp(_ any: Any) -> Op? {
    guard let d = any as? [String: Any] else { return nil }
    switch text(d, "kind") {
    case "Str":
        return .str(x: num(d, "x"), y: num(d, "y"), text: text(d, "text"), font: text(d, "font"), size: num(d, "size"),
                    fg: int(d, "fg"), bold: flag(d, "bold"), italic: flag(d, "italic"), underline: flag(d, "underline"),
                    spacing: num(d, "spacing"), weight: int(d, "weight"), variations: text(d, "variations"),
                    features: text(d, "features"))
    case "Fill": return .fill(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), color: int(d, "color"))
    case "Stroke":
        return .stroke(x1: num(d, "x1"), y1: num(d, "y1"), x2: num(d, "x2"), y2: num(d, "y2"), color: int(d, "color"), width: num(d, "width"))
    case "Pic": return .pic(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), src: text(d, "src"))
    case "Bitmap":
        let id = text(d, "id")
        Bitmaps.store(id, w: int(d, "pw"), h: int(d, "ph"), base64: text(d, "data"))
        return .bitmap(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), id: id)
    case "Shade": return .shade(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), color: int(d, "color"), alpha: num(d, "alpha"))
    case "Round":
        return .round(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), r: num(d, "r"), color: int(d, "color"),
                      alpha: num(d, "alpha"), stroke: num(d, "stroke"))
    case "Poly": return .poly(points: points(d), color: int(d, "color"), alpha: num(d, "alpha"))
    case "Line": return .line(points: points(d), color: int(d, "color"), width: num(d, "width"))
    case "Font":
        WebFonts.store(text(d, "id"), base64: text(d, "data"))
        return .font
    case "Clip":
        let radii = (d["radii"] as? [Any] ?? []).map { max(0, (($0 as? NSNumber)?.doubleValue ?? 0)) }
        return .clip(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), radii: radii.count == 4 ? radii : [])
    case "Unclip": return .unclip
    case "Cursor": return .cursor(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), shape: text(d, "shape"))
    case "Caret": return .caret(x: num(d, "x"), y: num(d, "y"), h: num(d, "h"))
    case "Tip": return .tip(x: num(d, "x"), y: num(d, "y"), w: num(d, "w"), h: num(d, "h"), text: text(d, "text"))
    default: return nil
    }
}

/// Images sent as `Bitmap` ops, kept by id so a later view can omit the data (std.app.3).
enum Bitmaps {
    private static var images: [String: NSImage] = [:]
    private static let lock = NSLock()

    static func image(_ id: String) -> NSImage? {
        lock.lock(); defer { lock.unlock() }
        return images[id]
    }

    /// Decodes `R, G, B, A` bytes (non-premultiplied) to an image; empty data keeps what `id` has.
    static func store(_ id: String, w: Int, h: Int, base64: String) {
        guard !base64.isEmpty, w > 0, h > 0, let data = Data(base64Encoded: base64), data.count == w * h * 4 else { return }
        var px = [UInt8](data)
        for i in stride(from: 0, to: px.count, by: 4) {
            let a = UInt16(px[i + 3])
            for c in 0..<3 { px[i + c] = UInt8((UInt16(px[i + c]) * a + 127) / 255) }
        }
        guard let provider = CGDataProvider(data: Data(px) as CFData),
              let cg = CGImage(width: w, height: h, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: w * 4,
                               space: CGColorSpaceCreateDeviceRGB(),
                               bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                               provider: provider, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
        else { return }
        lock.lock(); defer { lock.unlock() }
        images[id] = NSImage(cgImage: cg, size: NSSize(width: w, height: h))
    }
}

/// Web fonts sent as `Font` ops, kept by id; a `Str` whose font is `web:<id>` is drawn in one (std.app.3).
enum WebFonts {
    private static var descriptors: [String: CTFontDescriptor] = [:]
    private static let lock = NSLock()

    /// Registers the TrueType/OpenType bytes under `id`; empty or unreadable data keeps what `id` has.
    static func store(_ id: String, base64: String) {
        guard !base64.isEmpty, let data = Data(base64Encoded: base64),
              let d = CTFontManagerCreateFontDescriptorFromData(data as CFData) else { return }
        lock.lock(); defer { lock.unlock() }
        descriptors[id] = d
    }

    static func font(_ id: String, _ size: CGFloat) -> NSFont? {
        lock.lock(); defer { lock.unlock() }
        guard let d = descriptors[id] else { return nil }
        return CTFontCreateWithFontDescriptor(d, size, nil) as NSFont
    }
}

/// Writes events to standard output, one JSON object per line (std.app.8).
final class Outbox {
    static let shared = Outbox()
    private let queue = DispatchQueue(label: "std.app.outbox")
    private var greeted = false
    /// std.app.46: `open` events that came before the first event wait for it, so the program
    /// always hears `start` first (Finder opens a file as the app launches).
    private var early: [[String: Any]] = []

    func send(_ kind: String, _ fields: [String: Any] = [:]) {
        queue.async {
            var e = fields
            e["kind"] = kind
            if !self.greeted {
                if kind == "open" {
                    self.early.append(e)
                    return
                }
                e["v"] = 1
                self.greeted = true
            }
            self.write(e)
            for o in self.early { self.write(o) }
            self.early.removeAll()
        }
    }

    private func write(_ e: [String: Any]) {
        guard let data = try? JSONSerialization.data(withJSONObject: e, options: [.sortedKeys]) else { return }
        FileHandle.standardOutput.write(data)
        FileHandle.standardOutput.write(Data([0x0a]))
    }
}

/// std.app.13: the advance width in points of each requested run, in the font a `Str` op
/// of the same family, size and weight is drawn in, sent back as one `measured` event whose
/// `text` is the widths joined by commas.
func answerMeasure(_ runs: [[String: Any]]) {
    var fonts: [String] = []
    let widths = runs.map { r -> String in
        let (f0, used) = fontUsed(text(r, "font"), num(r, "size"), bold: flag(r, "bold"), italic: flag(r, "italic"),
                                 weight: int(r, "weight"), variations: text(r, "variations"))
        let f = applyFeatures(f0, text(r, "features")) // std.app.43
        fonts.append(used.replacingOccurrences(of: ",", with: " "))
        let w = (text(r, "text") as NSString).size(withAttributes: [.font: f]).width
        return String(format: "%.3f", Double(w))
    }
    // std.app.28: the family each run was measured in.
    Outbox.shared.send("measured", ["text": widths.joined(separator: ","), "fonts": fonts.joined(separator: ",")])
}

/// Reads views from standard input on a background thread and hands each
/// one to `onView` on the main thread; `onEnd` runs when the input ends.
func readViews(onView: @escaping (String, String, Node) -> Void, onEnd: @escaping () -> Void) {
    Thread.detachNewThread {
        var first = true
        var viewSeq = 0
        /// Handles one line; false stops the reader.
        func take(_ line: String) -> Bool {
            guard let data = line.data(using: .utf8),
                  let obj = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
                  let kind = obj["t"] as? String
            else { return true }
            if kind == "measure" {
                answerMeasure(obj["runs"] as? [[String: Any]] ?? [])
                return true
            }
            if kind == "surface" {
                // std.gfx.8 (ADR 0957): map the program's shared frame buffers.
                if !Surfaces.attach(obj) {
                    FileHandle.standardError.write("AIL App Host: cannot map the surface\n".data(using: .utf8)!)
                }
                // std.gfx3d.9: a view that gave up on the direct route shows its copied frames.
                GpuSurfaces.copied(text(obj, "id"))
                return true
            }
            if kind == "text" {
                // std.gfx.7: text the program wants over the surface, in the host's fonts.
                Surfaces.setText(obj)
                return true
            }
            if kind == "rumble" {
                // std.gfx.17
                let n = Int(num(obj, "pad")), low = Double(num(obj, "low")), high = Double(num(obj, "high")), ms = Int(num(obj, "ms"))
                DispatchQueue.main.async { Pads.rumble(n, low, high, ms) }
                return true
            }
            if kind == "present" {
                Surfaces.present(obj)
                return true
            }
            if kind == "gpuport" {
                // std.gfx3d.9: receive the surfaces the program is about to send.
                GpuSurfaces.listen(obj)
                return true
            }
            if kind == "gpu" {
                // std.gfx3d.9: show a frame the program's GPU drew into an IOSurface.
                GpuSurfaces.present(obj)
                return true
            }
            if kind == "viewoff" {
                // std.gfx3d.35, std.gfx3d.37: take away what lies under the canvas's ops. Copied frames that
                // come back at another size stay until the next `surface` line replaces them (ADR 1902).
                if !flag(obj, "keep") { Surfaces.remove(text(obj, "id")) }
                GpuSurfaces.off(obj)
                return true
            }
            if kind == "popup" {
                // std.app.18: a native menu at (x, y) of the canvas `id`.
                let id = text(obj, "id"), x = num(obj, "x"), y = num(obj, "y")
                let items = obj["items"] as? [String] ?? []
                let entries = obj["entries"] as? [[String: Any]] ?? []
                DispatchQueue.main.async { showPopup(id: id, x: x, y: y, items: items, entries: entries) }
                return true
            }
            if kind == "menus" {
                // std.app.50: the app's menu bar, whole each time.
                let menus = obj["menus"] as? [[String: Any]] ?? []
                DispatchQueue.main.async { MenuBar.shared.show(menus) }
                return true
            }
            if kind == "pick" {
                // std.app.22: a native chooser; answered with `picked`.
                let id = text(obj, "id"), prompt = text(obj, "prompt"), folders = flag(obj, "folders"), start = text(obj, "start")
                let types = obj["types"] as? [String] ?? []
                DispatchQueue.main.async { showPick(id: id, prompt: prompt, folders: folders, start: start, types: types) }
                return true
            }
            if kind == "clipboard" {
                // std.app.26 (ADR 0982): the app puts text on the system clipboard.
                let t = text(obj, "text")
                DispatchQueue.main.async {
                    NSPasteboard.general.clearContents()
                    NSPasteboard.general.setString(t, forType: .string)
                }
                return true
            }
            if kind == "open" {
                // std.app.47: a URL, or a file path, the way the system opens it.
                let t = text(obj, "url")
                DispatchQueue.main.async {
                    let u = t.hasPrefix("/") ? URL(fileURLWithPath: t) : URL(string: t)
                    if let u = u { NSWorkspace.shared.open(u) }
                }
                return true
            }
            if kind == "reveal" {
                // std.app.48: the file selected in Finder.
                let p = text(obj, "path")
                DispatchQueue.main.async {
                    NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: p)])
                }
                return true
            }
            if kind == "awake" {
                // std.app.49: no idle system sleep while on (the display may sleep).
                let on = flag(obj, "on"), why = text(obj, "reason")
                DispatchQueue.main.async { Awake.set(on, why) }
                return true
            }
            if kind == "notify" || kind == "notify_ask" {
                // std.app.45: a system notification, or the permission prompt for them.
                let title = text(obj, "title"), body = text(obj, "body")
                DispatchQueue.main.async {
                    if kind == "notify" { Notify.post(title: title, body: body) } else { Notify.ask() }
                }
                return true
            }
            if kind == "drag" || kind == "zoom" {
                // std.app.25: in edge mode the app says when its strip is dragged or double-clicked.
                DispatchQueue.main.async { Edge.act(kind) }
                return true
            }
            if kind != "view" { return true }
            Hover.enabled = flag(obj, "hover")
            let hold = flag(obj, "hold") // std.app.58
            DispatchQueue.main.async { Hold.want(hold) }
            let pads = flag(obj, "pads") // std.app.59
            DispatchQueue.main.async { Pads.ask(pads) }
            Edge.wanted = flag(obj, "edge")
            if first {
                first = false
                if (obj["v"] as? NSNumber)?.intValue != 1 {
                    FileHandle.standardError.write("AIL App Host: the program speaks another protocol version\n".data(using: .utf8)!)
                    return false
                }
            }
            let title = obj["title"] as? String ?? "AIL"
            let focus = obj["focus"] as? String ?? ""
            let tree = decodeNode(obj["tree"])
            // std.app.35: the size the app asks for, from the first view line.
            if let z = obj["size"] as? [String: Any], let w = (z["w"] as? NSNumber)?.intValue, let h = (z["h"] as? NSNumber)?.intValue,
               WindowSize.requested == nil {
                WindowSize.requested = (w, h)
            }
            // std.app.55, std.app.56.
            var least: (Int, Int)?
            if let z = obj["min"] as? [String: Any], let w = (z["w"] as? NSNumber)?.intValue, let h = (z["h"] as? NSNumber)?.intValue {
                least = (w, h)
            }
            let full = flag(obj, "fullscreen")
            viewSeq += 1
            let seq = viewSeq
            let drops = flag(obj, "drops")
            // Only the newest waiting view is shown (std.app.40): an app that sends views faster than the
            // main thread shows them must not build a queue that key presses and closing wait behind.
            let job = WaitingView(title: title, focus: focus, tree: tree, drops: drops, seq: seq, least: least, full: full,
                                  back: (obj["background"] as? NSNumber)?.intValue)
            if WaitingViews.shared.offer(job) {
                // On the main queue like every other line, so the lines keep their order.
                DispatchQueue.main.async {
                    guard let job = WaitingViews.shared.take() else { return }
                    Drops.set(job.drops)
                    Backdrop.set(job.back)
                    onView(job.title, job.focus, job.tree)
                    WindowSize.shape(job.least, job.full)
                    // std.app.40: tell the app when the frame of this view line has been committed to the screen.
                    let shown = job.seq
                    CATransaction.begin()
                    CATransaction.setCompletionBlock {
                        Outbox.shared.send("presented", ["frame": shown, "at": ProcessInfo.processInfo.systemUptime * 1000])
                    }
                    CATransaction.commit()
                }
            }
            return true
        }
        // One pool a line: this thread has no run loop, so without it everything Foundation autoreleases
        // for a line, its pictures included, stays until the thread ends.
        while let line = readLine(strippingNewline: true) {
            if !autoreleasepool(invoking: { take(line) }) { break }
        }
        DispatchQueue.main.async { onEnd() }
    }
}

/// A `view` line that has been read and not yet shown.
struct WaitingView {
    let title: String
    let focus: String
    let tree: Node
    let drops: Bool
    let seq: Int
    let least: (Int, Int)?
    let full: Bool
    let back: Int?
}

/// The newest `view` line that waits for the main thread (std.app.40). One that was still waiting when a
/// newer one came is skipped; the two share the newer one's `presented` event.
final class WaitingViews {
    static let shared = WaitingViews()
    private let lock = NSLock()
    private var newest: WaitingView?
    private var asked = false

    /// From the reader's thread. True when the main thread has to be asked to show it; false when it
    /// has been asked already and will take this one instead of the one before.
    func offer(_ job: WaitingView) -> Bool {
        lock.lock()
        defer { lock.unlock() }
        newest = job
        if asked { return false }
        asked = true
        return true
    }

    /// On the main thread: the view to show, if one waits.
    func take() -> WaitingView? {
        lock.lock()
        defer { lock.unlock() }
        asked = false
        let job = newest
        newest = nil
        return job
    }
}

/// std.app.58: the held pointer. It is hidden and cut loose from the mouse, whose movement
/// arrives as `deltaX` and `deltaY`. Let go when the app stops asking or the window loses the
/// keyboard; taken again by the next press. Main thread only.
enum Hold {
    static var wanted = false
    static var held = false
    static var observing = false
    static var due = false // newly asked for and not yet taken

    static func want(_ on: Bool) {
        if !observing {
            observing = true
            NotificationCenter.default.addObserver(forName: NSWindow.didResignKeyNotification, object: nil, queue: .main) { _ in release() }
            NotificationCenter.default.addObserver(forName: NSWindow.didBecomeKeyNotification, object: nil, queue: .main) { _ in
                if due { take() }
            }
        }
        let fresh = on && !wanted
        wanted = on
        if !on {
            due = false
            release()
        } else if fresh {
            due = true
            take()
        }
    }

    static func take() {
        guard wanted, !held, NSApp.isActive, NSApp.keyWindow != nil else { return }
        held = true
        due = false
        CGAssociateMouseAndMouseCursorPosition(0)
        NSCursor.hide()
    }

    static func release() {
        guard held else { return }
        held = false
        CGAssociateMouseAndMouseCursorPosition(1)
        NSCursor.unhide()
    }
}

/// std.app.16: whether the program wants `move` and `leave` events.
enum Hover {
    static var enabled = false
}

/// std.app.25 (ADR 0981): edge mode. The app draws up to the window's top edge; the
/// title bar is hidden, the traffic lights stay, and the app is told the room they take.
/// SwiftUI's own window keeps a title-bar band over the content whatever its style
/// mask says, so edge mode moves the tree into a plain AppKit window of our own.
enum Edge {
    static var wanted = false
    static var applied = false
    static var retrying = false
    static var lastEvent: NSEvent?
    /// Our window, once edge mode is on.
    static var own: NSWindow?

    /// The window controls' room in points: their right edge plus a gap, and the title bar's height.
    static func insets(_ w: NSWindow?) -> [String: Any] {
        var f = screen(own ?? w)
        f["menu_bar"] = true // std.app.50: the screen's menu bar is there in edge mode too
        // Our own window when there is one: a canvas is sized before it joins a window,
        // and one from the closed SwiftUI window has none, so `w` alone can miss it.
        guard applied, let w = own ?? w else { f["inset_left"] = 0; f["inset_top"] = 0; return f }
        let right = w.standardWindowButton(.zoomButton)?.frame.maxX ?? 70
        let top = w.frame.height - w.contentLayoutRect.height
        f["inset_left"] = right + 8
        f["inset_top"] = max(top, 0)
        return f
    }

    /// The main display's size in points, and the scale of the display the window is on (std.app.31, ADR 1017).
    static func screen(_ w: NSWindow? = nil) -> [String: Any] {
        guard let s = NSScreen.main else { return [:] }
        return ["screen_w": s.frame.width, "screen_h": s.frame.height, "scale": w?.backingScaleFactor ?? s.backingScaleFactor]
    }

    /// The app's window: ours in edge mode, else the one a canvas sits in, the key or first visible one.
    static func window(_ w: NSWindow?) -> NSWindow? {
        own ?? w ?? CanvasView.registry.values.first?.window ?? NSApp.keyWindow
            ?? NSApp.windows.first(where: { $0.isVisible && $0.contentView != nil })
    }

    /// Once the app asks for edge mode: a plain window with a transparent, title-less
    /// title bar whose content reaches the top edge, holding the same tree; the SwiftUI
    /// window closes. Every canvas then reports its size again so the app learns the insets.
    static func apply(_ model: Model) {
        guard wanted, !applied else { return }
        guard let old = window(nil) else {
            // The first view can arrive before any window exists: try again shortly,
            // or the app would wait for its next view to get its insets.
            if !retrying {
                retrying = true
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.05) {
                    retrying = false
                    apply(model)
                }
            }
            return
        }
        applied = true
        let win = NSWindow(contentRect: old.frame,
                           styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView],
                           backing: .buffered, defer: false)
        win.title = old.title
        win.titlebarAppearsTransparent = true
        win.titleVisibility = .hidden
        win.titlebarSeparatorStyle = .none
        win.isMovableByWindowBackground = false
        // The title bar's own drag handling is off: the app says when to move (`drag`).
        win.isMovable = false
        win.isReleasedWhenClosed = false
        win.minSize = NSSize(width: 320, height: 200)
        win.backgroundColor = .windowBackgroundColor
        Backdrop.apply(win)
        let hosting = NSHostingView(rootView: Root(model: model))
        hosting.autoresizingMask = [.width, .height]
        // The tree fills the whole window, title bar included, whenever SwiftUI lays it out:
        // with the safe area left on, a layout before the window showed stopped a title bar short.
        if #available(macOS 13.3, *) { hosting.safeAreaRegions = [] }
        win.contentView = WindowSize.contained(hosting)
        win.setFrame(old.frame, display: false)
        WindowSize.keep(win)
        own = win
        win.makeKeyAndOrderFront(nil)
        old.orderOut(nil)
        old.close()
        FileHandle.standardError.write("AIL App Host: edge mode on (std.app.25)\n".data(using: .utf8)!)
        // The new window's canvases are built over the next turns: report once now and
        // once when they are in place, so the app always learns the insets.
        DispatchQueue.main.async {
            for v in CanvasView.registry.values { v.reportSize() }
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.2) {
            for v in CanvasView.registry.values { v.reportSize() }
        }
    }

    static func act(_ kind: String) {
        guard let w = window(nil) else { return }
        if kind == "zoom" { w.zoom(nil); return }
        if let e = lastEvent {
            w.isMovable = true
            w.performDrag(with: e)
        }
    }
}

/// std.app.18: shows `items` (or `entries`, when there are any) as a menu and answers with a
/// `popup` event whose `text` is the chosen label (an entry's `id`), or empty if dismissed.
func showPopup(id: String, x: Double, y: Double, items: [String], entries: [[String: Any]]) {
    guard let view = CanvasView.registry[id] else {
        Outbox.shared.send("popup", ["id": id, "text": ""])
        return
    }
    let picker = MenuPicker()
    let menu = NSMenu()
    menu.autoenablesItems = false
    if entries.isEmpty {
        for label in items {
            let item = NSMenuItem(title: label, action: #selector(MenuPicker.pick(_:)), keyEquivalent: "")
            item.target = picker
            item.representedObject = label
            menu.addItem(item)
        }
    }
    for e in entries {
        menu.addItem(menuItem(e, target: picker, action: #selector(MenuPicker.pick(_:))))
    }
    menu.popUp(positioning: nil, at: NSPoint(x: x, y: y), in: view)
    Outbox.shared.send("popup", ["id": id, "text": picker.chosen])
}

final class MenuPicker: NSObject {
    var chosen = ""
    @objc func pick(_ sender: NSMenuItem) { chosen = sender.representedObject as? String ?? sender.title }
}

/// std.app.22: shows an open panel for a folder or a file and answers with a `picked` event
/// whose `text` is the chosen path, empty if the user cancelled.
func showPick(id: String, prompt: String, folders: Bool, start: String, types: [String] = []) {
    let panel = NSOpenPanel()
    panel.canChooseDirectories = folders
    panel.canChooseFiles = !folders
    // `types` (ADR 1625): only files with these extensions.
    let allowed = types.compactMap { UTType(filenameExtension: $0) }
    if !folders && !allowed.isEmpty { panel.allowedContentTypes = allowed }
    panel.allowsMultipleSelection = false
    panel.prompt = "Choose"
    panel.message = prompt
    if !start.isEmpty { panel.directoryURL = URL(fileURLWithPath: start) }
    let finish: (NSApplication.ModalResponse) -> Void = { r in
        let path = r == .OK ? (panel.url?.path ?? "") : ""
        Outbox.shared.send("picked", ["id": id, "text": path])
    }
    if let w = NSApp.keyWindow {
        panel.beginSheetModal(for: w, completionHandler: finish)
    } else {
        panel.begin(completionHandler: finish)
    }
}

/// std.app.49: the one activity that keeps the Mac from idle sleep, while the app asks.
enum Awake {
    static var token: NSObjectProtocol?
    static func set(_ on: Bool, _ reason: String) {
        if on, token == nil {
            token = ProcessInfo.processInfo.beginActivity(options: [.idleSystemSleepDisabled, .userInitiated], reason: reason.isEmpty ? "AIL app" : reason)
        } else if !on, let t = token {
            ProcessInfo.processInfo.endActivity(t)
            token = nil
        }
    }
}
