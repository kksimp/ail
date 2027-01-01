// The `Canvas` node (std.app.3-4): an AppKit view that draws the display
// list with Core Graphics and reports clicks, scrolling, keys and its size.

import AppKit
import SwiftUI

/// The monospace font a canvas's cell size is measured in (std.app.5).
let cellFont = NSFont.monospacedSystemFont(ofSize: 13, weight: .regular)

/// The natural line height of `sans` at 13 points, whole points (std.app.34).
func sansLine() -> Double {
    let f = NSFont.systemFont(ofSize: 13, weight: .regular)
    return Double(ceil(f.ascender - f.descender + f.leading))
}

/// Whether `s` holds one of AppKit's stand-ins for a key with no character (F13, Find, Undo; U+F700 up).
/// They are not text, so no `key` event carries them (std.app.5). U+F8FF, the Apple logo, is text.
func isFunctionKey(_ s: String) -> Bool {
    s.unicodeScalars.contains { (0xF700...0xF7FF).contains($0.value) }
}

func color(_ c: Int) -> NSColor {
    NSColor(srgbRed: CGFloat((c >> 16) & 0xff) / 255, green: CGFloat((c >> 8) & 0xff) / 255,
            blue: CGFloat(c & 0xff) / 255, alpha: 1)
}

func font(_ family0: String, _ size: Double, bold: Bool, italic: Bool, weight: Int = 0, variations: String = "") -> NSFont {
    return fontUsed(family0, size, bold: bold, italic: italic, weight: weight, variations: variations).0
}

/// std.app.39: the AppKit weight of a CSS weight 1-1000, through the system's named weights.
func appKitWeight(_ css: Int) -> NSFont.Weight {
    let pts: [(Double, Double)] = [(100, -0.8), (200, -0.6), (300, -0.4), (400, 0), (500, 0.23), (600, 0.3), (700, 0.4), (800, 0.56), (900, 0.62)]
    let w = Double(min(max(css, 1), 1000))
    if w <= pts[0].0 { return NSFont.Weight(rawValue: CGFloat(pts[0].1)) }
    for i in 1..<pts.count where w <= pts[i].0 {
        let (x0, y0) = pts[i - 1], (x1, y1) = pts[i]
        return NSFont.Weight(rawValue: CGFloat(y0 + (y1 - y0) * (w - x0) / (x1 - x0)))
    }
    return NSFont.Weight(rawValue: 0.62)
}

/// std.app.39: the axis values of CSS `font-variation-settings` (`"wdth" 25, "ROND" 0`), keyed by the axis tag as a number.
func variationAxes(_ css: String) -> [NSNumber: NSNumber] {
    var out: [NSNumber: NSNumber] = [:]
    for part in css.split(separator: ",") {
        let bits = part.split(whereSeparator: { $0 == " " || $0 == "\t" })
        guard bits.count == 2, let v = Double(bits[1]) else { continue }
        var tag = String(bits[0])
        guard let q = tag.first, q == "\"" || q == "'", tag.last == q else { continue }
        tag = String(tag.dropFirst().dropLast())
        let u = Array(tag.utf8)
        guard u.count == 4 else { continue }
        let id = (UInt32(u[0]) << 24) | (UInt32(u[1]) << 16) | (UInt32(u[2]) << 8) | UInt32(u[3])
        out[NSNumber(value: id)] = NSNumber(value: v)
    }
    return out
}

/// std.app.39: `f` with the axis values set, the face's own default for every axis left out.
func applyVariations(_ f: NSFont, weight: Int, variations: String) -> NSFont {
    var axes = variationAxes(variations)
    if weight > 0 && axes[NSNumber(value: 0x7767_6874 as UInt32)] == nil { axes[NSNumber(value: 0x7767_6874 as UInt32)] = NSNumber(value: weight) }
    if axes.isEmpty { return f }
    let key = NSFontDescriptor.AttributeName(rawValue: kCTFontVariationAttribute as String)
    let d = f.fontDescriptor.addingAttributes([key: axes])
    return NSFont(descriptor: d, size: f.pointSize) ?? f
}

/// std.app.43: the OpenType features of CSS `font-feature-settings` (`"tnum" 1, "liga" 0`, `"smcp"` for 1,
/// `on` and `off` for 1 and 0), as Core Text's feature settings by tag.
func featureSettings(_ css: String) -> [[String: Any]] {
    var out: [[String: Any]] = []
    for part in css.split(separator: ",") {
        let bits = part.split(whereSeparator: { $0 == " " || $0 == "\t" })
        guard let first = bits.first else { continue }
        var tag = String(first)
        guard let q = tag.first, q == "\"" || q == "'", tag.last == q, tag.count == 6 else { continue }
        tag = String(tag.dropFirst().dropLast())
        var value = 1
        if bits.count > 1 {
            switch bits[1] {
            case "on": value = 1
            case "off": value = 0
            default: guard let v = Int(bits[1]) else { continue }; value = v
            }
        }
        out.append([kCTFontOpenTypeFeatureTag as String: tag, kCTFontOpenTypeFeatureValue as String: value])
    }
    return out
}

/// std.app.43: `f` with the features of `css` set; `f` itself when there are none.
func applyFeatures(_ f: NSFont, _ css: String) -> NSFont {
    if css.isEmpty { return f }
    let settings = featureSettings(css)
    if settings.isEmpty { return f }
    let d = f.fontDescriptor.addingAttributes([.featureSettings: settings])
    return NSFont(descriptor: d, size: f.pointSize) ?? f
}

/// The installed font families, lower-cased, for std.app.28.
private let installedFamilies: Set<String> = Set(NSFontManager.shared.availableFontFamilies.map { $0.lowercased() })

/// Resolves a CSS `font-family` list (std.app.28): the first installed family wins,
/// else the list's first generic (`serif`, `mono` for monospace, `sans` otherwise).
/// Returns the host face or the installed family's name.
func resolveFamily(_ list: String) -> String {
    var generic = ""
    for part in list.split(separator: ",") {
        var f = part.trimmingCharacters(in: .whitespaces)
        if f.count >= 2, let q = f.first, (q == "\"" || q == "'"), f.last == q {
            f = String(f.dropFirst().dropLast()).trimmingCharacters(in: .whitespaces)
        }
        if f.isEmpty { continue }
        let low = f.lowercased()
        switch low {
        case "serif": if generic.isEmpty { generic = "serif" }
        case "monospace", "ui-monospace", "mono": if generic.isEmpty { generic = "mono" }
        case "sans-serif", "system-ui", "ui-sans-serif", "sans", "-apple-system", "blinkmacsystemfont":
            if generic.isEmpty { generic = "sans" }
        default:
            if installedFamilies.contains(low) {
                return NSFontManager.shared.availableFontFamilies.first { $0.lowercased() == low } ?? f
            }
        }
    }
    return generic.isEmpty ? "sans" : generic
}

/// The font a `Str` of this family is drawn in and the family the host chose (std.app.28).
func fontUsed(_ family0: String, _ size: Double, bold: Bool, italic: Bool, weight: Int = 0, variations: String = "") -> (NSFont, String) {
    let s = CGFloat(size > 0 ? size : 13)
    let w: NSFont.Weight = weight > 0 ? appKitWeight(weight) : bold ? .bold : .regular
    var f: NSFont
    if family0.hasPrefix("web:") {
        if let wf = WebFonts.font(String(family0.dropFirst(4)), s) {
            return (applyVariations(wf, weight: weight, variations: variations), family0)
        }
        return (NSFont.systemFont(ofSize: s, weight: w), "sans")
    }
    let family = (family0 == "mono" || family0 == "sans" || family0 == "serif") ? family0 : resolveFamily(family0)
    switch family {
    case "sans": f = NSFont.systemFont(ofSize: s, weight: w)
    case "serif":
        let sys = NSFont.systemFont(ofSize: s, weight: w)
        f = sys.fontDescriptor.withDesign(.serif).flatMap { NSFont(descriptor: $0, size: s) } ?? sys
    case "mono": f = NSFont.monospacedSystemFont(ofSize: s, weight: w)
    default:
        var traits: NSFontDescriptor.SymbolicTraits = []
        if weight > 0 ? weight >= 600 : bold { traits.insert(.bold) }
        if italic { traits.insert(.italic) }
        let d = NSFontDescriptor(fontAttributes: [.family: family]).withSymbolicTraits(traits)
        f = NSFont(descriptor: d, size: s) ?? NSFont(descriptor: NSFontDescriptor(fontAttributes: [.family: family]), size: s)
            ?? NSFont.systemFont(ofSize: s, weight: w)
        return (f, family)
    }
    if italic { f = NSFontManager.shared.convert(f, toHaveTrait: .italicFontMask) }
    return (f, family)
}

struct CanvasRep: NSViewRepresentable {
    let id: String
    let ops: [Op]

    func makeNSView(context: Context) -> CanvasView {
        let v = CanvasView()
        v.canvasId = id
        v.ops = ops
        v.dropsChanged()
        return v
    }

    func updateNSView(_ v: CanvasView, context: Context) {
        v.canvasId = id
        v.ops = ops
        v.needsDisplay = true
    }
}

final class CanvasView: NSView {
    /// Canvases by id, so a `popup` (std.app.18) finds the view to show its menu in.
    static var registry: [String: CanvasView] = [:]
    var canvasId = "" { didSet { CanvasView.registry[canvasId] = self } }
    private var lastMove = Date.distantPast
    var ops: [Op] = [] { didSet { regionsChanged() } }
    private var reported = CGSize.zero
    /// std.app.41-42: the `Cursor` and `Tip` rectangles of `ops`, in order (the later wins).
    private var cursors: [(NSRect, String)] = []
    private var tips: [(NSRect, String)] = []

    override var isFlipped: Bool { true }
    override var acceptsFirstResponder: Bool { true }
    /// In edge mode the canvas lies under the title bar; only the app's `drag` line moves the window (std.app.25).
    override var mouseDownCanMoveWindow: Bool { false }

    override func setFrameSize(_ size: NSSize) {
        super.setFrameSize(size)
        if size != reported {
            reported = size
            reportSize()
        }
    }

    /// A canvas that joins a window reports again: its first size came before it had one.
    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        if let w = window { Backdrop.apply(w) }
        if window != nil && reported != .zero { reportSize() }
    }

    // std.app.51: files dragged from Finder, taken only while the app wants them.
    func dropsChanged() {
        if Drops.enabled { registerForDraggedTypes([.fileURL]) } else { unregisterDraggedTypes() }
    }

    private func draggedFiles(_ s: NSDraggingInfo) -> [URL] {
        let only: [NSPasteboard.ReadingOptionKey: Any] = [.urlReadingFileURLsOnly: true]
        return s.draggingPasteboard.readObjects(forClasses: [NSURL.self], options: only) as? [URL] ?? []
    }

    override func draggingEntered(_ s: NSDraggingInfo) -> NSDragOperation { draggedFiles(s).isEmpty ? [] : .copy }
    override func draggingUpdated(_ s: NSDraggingInfo) -> NSDragOperation { .copy }

    override func performDragOperation(_ s: NSDraggingInfo) -> Bool {
        let files = draggedFiles(s)
        if files.isEmpty { return false }
        let p = convert(s.draggingLocation, from: nil)
        Drops.send(files, id: canvasId, x: p.x, y: p.y)
        return true
    }

    /// std.app.31: the window went to a display with another scale.
    override func viewDidChangeBackingProperties() {
        super.viewDidChangeBackingProperties()
        if window != nil && reported != .zero { reportSize() }
    }

    /// `resize` (std.app.5) with the edge-mode insets (std.app.25).
    func reportSize() {
        let size = reported
        let cell = ("M" as NSString).size(withAttributes: [.font: cellFont])
        let lineH = ceil(cellFont.ascender - cellFont.descender + cellFont.leading)
        var f = Edge.insets(window)
        f["id"] = canvasId
        f["dx"] = size.width
        f["dy"] = size.height
        f["cell_w"] = cell.width
        f["cell_h"] = lineH
        f["sans_line"] = sansLine()
        Outbox.shared.send("resize", f)
    }

    /// std.gfx3d.9: the views showing a GPU surface under this canvas's ops, once one arrives.
    var gpu: (surface: GpuView, ops: OpsView)?

    override func draw(_ dirty: NSRect) {
        guard let g = NSGraphicsContext.current?.cgContext else { return }
        // With a GPU surface the ops are drawn by the view above it.
        if gpu != nil {
            gpu?.ops.needsDisplay = true
            return
        }
        (Backdrop.color ?? NSColor.textBackgroundColor).setFill()
        bounds.fill()
        // std.gfx.8: the shared frame lies under the canvas's ops.
        Surfaces.draw(canvasId, in: g, bounds: bounds)
        paint(g)
    }

    func paint(_ g: CGContext) {
        for op in ops {
            switch op {
            case let .fill(x, y, w, h, c):
                color(c).setFill()
                NSRect(x: x, y: y, width: w, height: h).fill()
            case let .str(x, y, s, family, size, fg, bold, italic, underline, spacing, weight, variations, features):
                let f = applyFeatures(font(family, size, bold: bold, italic: italic, weight: weight, variations: variations), features)
                var attrs: [NSAttributedString.Key: Any] = [.font: f,
                                                            .foregroundColor: color(fg)]
                if underline { attrs[.underlineStyle] = NSUnderlineStyle.single.rawValue }
                // std.app.36: letter-spacing is Core Text's kern, added after each character.
                if spacing != 0 { attrs[.kern] = spacing }
                (s as NSString).draw(at: NSPoint(x: x, y: y), withAttributes: attrs)
            case let .stroke(x1, y1, x2, y2, c, width):
                let p = NSBezierPath()
                p.move(to: NSPoint(x: x1, y: y1))
                p.line(to: NSPoint(x: x2, y: y2))
                p.lineWidth = CGFloat(width > 0 ? width : 1)
                color(c).setStroke()
                p.stroke()
            case let .pic(x, y, w, h, src):
                let r = NSRect(x: x, y: y, width: w, height: h)
                if let img = NSImage(contentsOfFile: src) ?? URL(string: src).flatMap({ NSImage(contentsOf: $0) }) {
                    img.draw(in: r, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
                } else {
                    NSColor.quaternaryLabelColor.setFill()
                    r.fill()
                }
            case let .bitmap(x, y, w, h, id):
                let r = NSRect(x: x, y: y, width: w, height: h)
                if let img = Bitmaps.image(id) {
                    img.draw(in: r, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
                } else {
                    NSColor.quaternaryLabelColor.setFill()
                    r.fill()
                }
            case let .shade(x, y, w, h, c, a):
                // std.app.19: a fill with opacity `a`, clamped to 0...1.
                color(c).withAlphaComponent(CGFloat(min(max(a, 0), 1))).setFill()
                NSRect(x: x, y: y, width: w, height: h).fill(using: .sourceOver)
            case let .round(x, y, w, h, r, c, a, stroke):
                // std.app.32: a rounded rectangle; the radius is at most half the shorter side.
                let rr = CGFloat(min(max(r, 0), min(w, h) / 2))
                let p = NSBezierPath(roundedRect: NSRect(x: x, y: y, width: w, height: h), xRadius: rr, yRadius: rr)
                let tint = color(c).withAlphaComponent(CGFloat(min(max(a, 0), 1)))
                if stroke > 0 {
                    p.lineWidth = CGFloat(stroke)
                    tint.setStroke()
                    p.stroke()
                } else {
                    tint.setFill()
                    p.fill()
                }
            case let .poly(pts, c, a):
                if pts.count >= 6 {
                    let p = NSBezierPath()
                    p.windingRule = .nonZero
                    p.move(to: NSPoint(x: pts[0], y: pts[1]))
                    for k in 1..<(pts.count / 2) { p.line(to: NSPoint(x: pts[k * 2], y: pts[k * 2 + 1])) }
                    p.close()
                    color(c).withAlphaComponent(CGFloat(min(max(a, 0), 1))).setFill()
                    p.fill()
                }
            case let .line(pts, c, width):
                if pts.count >= 4 {
                    let p = NSBezierPath()
                    p.move(to: NSPoint(x: pts[0], y: pts[1]))
                    for k in 1..<(pts.count / 2) { p.line(to: NSPoint(x: pts[k * 2], y: pts[k * 2 + 1])) }
                    p.lineWidth = CGFloat(width > 0 ? width : 1)
                    p.lineCapStyle = .round
                    p.lineJoinStyle = .round
                    color(c).setStroke()
                    p.stroke()
                }
            case let .clip(x, y, w, h, radii):
                g.saveGState()
                if radii.count == 4, radii.reduce(0, +) > 0 {
                    g.addPath(roundedClipPath(x, y, w, h, radii))
                    g.clip()
                } else {
                    g.clip(to: CGRect(x: x, y: y, width: w, height: h))
                }
            case .unclip:
                g.restoreGState()
            case .font, .cursor, .tip, .caret:
                break
            }
        }
    }

    private func mods(_ e: NSEvent) -> [String: Any] {
        let f = e.modifierFlags
        return ["ctrl": f.contains(.control), "alt": f.contains(.option), "shift": f.contains(.shift), "meta": f.contains(.command)]
    }

    override func mouseDown(with e: NSEvent) {
        window?.makeFirstResponder(self)
        if !marked.isEmpty { inputContext?.discardMarkedText(); setComposing("", at: 0) }
        typed = ""
        Edge.lastEvent = e
        Hold.take() // std.app.58: a press takes the pointer again
        // A drag moves the window only once the app asks (std.app.25).
        if Edge.applied { window?.isMovable = false }
        press(e, "left")
    }
    override func rightMouseDown(with e: NSEvent) { press(e, "right") }
    override func otherMouseDown(with e: NSEvent) { press(e, "other") }

    // std.app.27 (ADR 0983): `down` before `click`, `up` on release, `move` while held.
    // AppKit delivers the drag and the release to the view that got the press.
    private func press(_ e: NSEvent, _ button: String) {
        Outbox.shared.send("down", pointer(e, button))
        Outbox.shared.send("click", pointer(e, button))
    }
    override func mouseUp(with e: NSEvent) { Outbox.shared.send("up", pointer(e, "left")) }
    override func rightMouseUp(with e: NSEvent) { Outbox.shared.send("up", pointer(e, "right")) }
    override func otherMouseUp(with e: NSEvent) { Outbox.shared.send("up", pointer(e, "other")) }
    override func mouseDragged(with e: NSEvent) { dragged(e) }
    override func rightMouseDragged(with e: NSEvent) { dragged(e) }
    override func otherMouseDragged(with e: NSEvent) { dragged(e) }

    // std.app.58: movement of a held pointer, added up and sent at most once per 16 ms.
    private var movedX: CGFloat = 0
    private var movedY: CGFloat = 0
    private var movedWaits = false

    private func held(_ e: NSEvent) {
        movedX += e.deltaX
        movedY += e.deltaY
        if movedWaits { return }
        movedWaits = true
        let wait = max(0, 0.016 - Date().timeIntervalSince(lastMove))
        let p = convert(e.locationInWindow, from: nil)
        DispatchQueue.main.asyncAfter(deadline: .now() + wait) { [weak self] in
            guard let self = self else { return }
            self.movedWaits = false
            self.lastMove = Date()
            Outbox.shared.send("move", ["id": self.canvasId, "x": p.x, "y": p.y, "dx": self.movedX, "dy": self.movedY])
            self.movedX = 0
            self.movedY = 0
        }
    }

    private func dragged(_ e: NSEvent) {
        if Hold.held { held(e); return }
        guard Date().timeIntervalSince(lastMove) >= 0.016 else { return }
        lastMove = Date()
        let p = convert(e.locationInWindow, from: nil)
        Outbox.shared.send("move", ["id": canvasId, "x": p.x, "y": p.y])
    }

    private func pointer(_ e: NSEvent, _ button: String) -> [String: Any] {
        let p = convert(e.locationInWindow, from: nil)
        var f = mods(e)
        f["id"] = canvasId
        f["x"] = p.x
        f["y"] = p.y
        f["text"] = button
        f["clicks"] = min(max(e.clickCount, 1), 3)
        return f
    }

    // std.app.16: pointer position, at most once per 16 ms, only while the program asks.
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        for t in trackingAreas { removeTrackingArea(t) }
        addTrackingArea(NSTrackingArea(rect: bounds, options: [.mouseMoved, .mouseEnteredAndExited, .cursorUpdate, .activeInKeyWindow, .inVisibleRect],
                                       owner: self, userInfo: nil))
    }

    /// std.app.41: the shape under the pointer when it enters the canvas.
    override func cursorUpdate(with e: NSEvent) {
        cursorAt(convert(e.locationInWindow, from: nil)).set()
    }

    override func mouseMoved(with e: NSEvent) {
        if Hold.held { held(e); return }
        if !cursors.isEmpty { cursorAt(convert(e.locationInWindow, from: nil)).set() }
        guard Hover.enabled, Date().timeIntervalSince(lastMove) >= 0.016 else { return }
        lastMove = Date()
        let p = convert(e.locationInWindow, from: nil)
        Outbox.shared.send("move", ["id": canvasId, "x": p.x, "y": p.y])
    }

    override func mouseExited(with e: NSEvent) {
        if Hover.enabled { Outbox.shared.send("leave", ["id": canvasId]) }
    }

    override func scrollWheel(with e: NSEvent) {
        // Points, positive when the content should move up (scrolling down).
        let k: CGFloat = e.hasPreciseScrollingDeltas ? 1 : 16
        let p = convert(e.locationInWindow, from: nil)
        var f = mods(e)
        f["id"] = canvasId
        f["x"] = p.x
        f["y"] = p.y
        f["dx"] = -e.scrollingDeltaX * k
        f["dy"] = -e.scrollingDeltaY * k
        Outbox.shared.send("scroll", f)
    }

    override func keyDown(with e: NSEvent) {
        if MenuBar.shared.takes(e) { return } // std.app.50: a menu's shortcut is not also a `key`
        // std.app.23 (ADR 0978): Command-V brings the clipboard's text as `paste`.
        if e.modifierFlags.contains(.command), e.keyCode == 9,
           let s = NSPasteboard.general.string(forType: .string) {
            Outbox.shared.send("paste", ["id": canvasId, "text": s])
            return
        }
        // std.app.44 (ADR 1631): a text field's keys go through the input methods, which call
        // insertText, setMarkedText or doCommand below. Command shortcuts and other canvases keep the old path.
        if caret != nil && !e.modifierFlags.contains(.command) {
            keyEvent = e
            interpretKeyEvents([e])
            keyEvent = nil
            return
        }
        sendKey(e)
    }

    /// The `key` event for `e` (std.app.5, std.ui.7).
    func sendKey(_ e: NSEvent) {
        var f = mods(e)
        f["id"] = canvasId
        f["text"] = keyName(e)
        if (f["text"] as? String ?? "").isEmpty { return }
        f["repeat"] = e.isARepeat
        f["code"] = e.keyCode
        Outbox.shared.send("key", f)
    }

    // ---- std.app.44: input methods ----

    /// The text an input method is composing (marked text), "" when none.
    var marked = ""
    /// Text this canvas committed since the caret last moved by a click or a named key, so press-and-hold
    /// and other input methods that replace what was just typed can say which graphemes to take back.
    var typed = ""
    /// The key being interpreted, for doCommand and for the modifiers of committed text.
    var keyEvent: NSEvent?

    /// The last Caret op: (x, y, h), or nil when the canvas is not a text field.
    var caret: (Double, Double, Double)? {
        var c: (Double, Double, Double)? = nil
        for op in ops { if case let .caret(x, y, h) = op { c = (x, y, h) } }
        return c
    }

    /// A key the input methods did not use (an arrow, Return, Backspace, Control-A): its old `key` event.
    override func doCommand(by selector: Selector) {
        typed = ""
        if let e = keyEvent { sendKey(e) }
    }

    override func resignFirstResponder() -> Bool {
        if !marked.isEmpty {
            inputContext?.discardMarkedText()
            setComposing("", at: 0)
        }
        typed = ""
        return super.resignFirstResponder()
    }

    /// One `key` event per grapheme of committed text, with the modifiers of the key that committed it.
    func sendText(_ s: String) {
        // A Command or Control chord is a shortcut, never text (kksimp/ail#2853).
        let now = NSApp.currentEvent
        if let e = keyEvent ?? (now?.type == .keyDown ? now : nil),
           e.modifierFlags.contains(.command) || e.modifierFlags.contains(.control) { return }
        for ch in s where !isFunctionKey(String(ch)) {
            var f: [String: Any] = keyEvent.map { mods($0) } ?? [:]
            f["id"] = canvasId
            f["text"] = String(ch)
            Outbox.shared.send("key", f)
        }
    }

    /// `compose` with the marked text and the caret in it, in characters (unicode scalars).
    func setComposing(_ s: String, at utf16: Int) {
        if s == marked && !s.isEmpty { return }
        marked = s
        let prefix = String(s.utf16.prefix(max(0, min(utf16, s.utf16.count)))) ?? s
        Outbox.shared.send("compose", ["id": canvasId, "text": s, "x": prefix.unicodeScalars.count])
    }

    /// Takes back committed graphemes an input method replaces (`range` is in `typed`, UTF-16): one
    /// `backspace` each.
    func takeBack(_ range: NSRange) {
        guard range.location != NSNotFound, range.length > 0, range.location <= typed.utf16.count else { return }
        let ns = typed as NSString
        let gone = ns.substring(from: range.location)
        for _ in gone { Outbox.shared.send("key", ["id": canvasId, "text": "backspace"]) }
        typed = ns.substring(to: range.location)
    }

    // std.app.20 (ADR 0956): key release, with the same name and hardware code.
    override func keyUp(with e: NSEvent) {
        var f = mods(e)
        f["id"] = canvasId
        f["text"] = keyName(e)
        if (f["text"] as? String ?? "").isEmpty { return }
        f["code"] = e.keyCode
        Outbox.shared.send("keyup", f)
    }

    /// The key as std.ui names it (std.ui.7): a name for special keys, else
    /// the typed character, unshifted while Control or Command is held.
    private func keyName(_ e: NSEvent) -> String {
        switch e.keyCode {
        case 36, 76: return "enter"
        case 48: return "tab"
        case 51: return "backspace"
        case 117: return "delete"
        case 53: return "escape"
        case 114: return "insert" // the Help key, where other keyboards have Insert
        case 126: return "up"
        case 125: return "down"
        case 123: return "left"
        case 124: return "right"
        case 115: return "home"
        case 119: return "end"
        case 116: return "pageup"
        case 121: return "pagedown"
        case 122: return "f1"
        case 120: return "f2"
        case 99: return "f3"
        case 118: return "f4"
        case 96: return "f5"
        case 97: return "f6"
        case 98: return "f7"
        case 100: return "f8"
        case 101: return "f9"
        case 109: return "f10"
        case 103: return "f11"
        case 111: return "f12"
        default: break
        }
        let chord = e.modifierFlags.contains(.control) || e.modifierFlags.contains(.command)
        let s = (chord ? e.charactersIgnoringModifiers : e.characters) ?? ""
        return isFunctionKey(s) ? "" : s
    }
}

// std.app.44 (ADR 1631): the canvas as a text input client, so input methods, dead keys, press-and-hold
// accents, the emoji picker and dictation reach a drawn text field. Committed text becomes `key` events,
// composed text `compose` events; the candidate windows sit by the Caret op.
extension CanvasView: NSTextInputClient {
    private func string(_ any: Any) -> String {
        (any as? NSAttributedString)?.string ?? (any as? String) ?? ""
    }

    func insertText(_ string: Any, replacementRange: NSRange) {
        let s = self.string(string)
        if marked.isEmpty { takeBack(replacementRange) } else { setComposing("", at: 0) }
        sendText(s)
        typed += s
        if typed.count > 64 { typed = String(typed.suffix(32)) }
    }

    func setMarkedText(_ string: Any, selectedRange: NSRange, replacementRange: NSRange) {
        let s = self.string(string)
        if marked.isEmpty { takeBack(replacementRange) }
        if s.isEmpty && marked.isEmpty { return }
        setComposing(s, at: selectedRange.location)
    }

    func unmarkText() {
        if marked.isEmpty { return }
        let s = marked
        setComposing("", at: 0)
        sendText(s)
        typed += s
    }

    func selectedRange() -> NSRange {
        NSRange(location: typed.utf16.count + marked.utf16.count, length: 0)
    }

    func markedRange() -> NSRange {
        marked.isEmpty ? NSRange(location: NSNotFound, length: 0) : NSRange(location: typed.utf16.count, length: marked.utf16.count)
    }

    func hasMarkedText() -> Bool { !marked.isEmpty }

    func attributedSubstring(forProposedRange range: NSRange, actualRange: NSRangePointer?) -> NSAttributedString? {
        let all = (typed + marked) as NSString
        guard range.location != NSNotFound, range.location <= all.length else { return nil }
        let r = NSRange(location: range.location, length: min(range.length, all.length - range.location))
        actualRange?.pointee = r
        return NSAttributedString(string: all.substring(with: r))
    }

    func validAttributesForMarkedText() -> [NSAttributedString.Key] { [] }

    /// The caret's rectangle on the screen: where candidate windows and the emoji picker open.
    func firstRect(forCharacterRange range: NSRange, actualRange: NSRangePointer?) -> NSRect {
        guard let c = caret, let w = window else { return .zero }
        let r = convert(NSRect(x: c.0, y: c.1, width: 1, height: max(c.2, 1)), to: nil)
        return w.convertToScreen(r)
    }

    func characterIndex(for point: NSPoint) -> Int { NSNotFound }
}

// std.app.41-42 (ADR 1629): pointer shapes and tooltips over rectangles of the canvas.
extension CanvasView: NSViewToolTipOwner {
    /// Reads the `Cursor` and `Tip` ops after a new view; tool tip rects are set again only when they changed,
    /// so a tooltip that is showing stays while the program redraws.
    func regionsChanged() {
        var cs: [(NSRect, String)] = []
        var ts: [(NSRect, String)] = []
        for op in ops {
            switch op {
            case let .cursor(x, y, w, h, shape): cs.append((NSRect(x: x, y: y, width: w, height: h), shape))
            case let .tip(x, y, w, h, text): ts.append((NSRect(x: x, y: y, width: w, height: h), text))
            default: break
            }
        }
        let tipsSame = ts.count == tips.count && zip(ts, tips).allSatisfy { p in p.0.0 == p.1.0 && p.0.1 == p.1.1 }
        cursors = cs
        if !tipsSame {
            tips = ts
            removeAllToolTips()
            for (r, _) in ts { addToolTip(r, owner: self, userData: nil) }
        }
        // std.app.44: the caret may have moved; input methods ask for its rectangle again.
        if caret != nil { inputContext?.invalidateCharacterCoordinates() }
        // The pointer may now be over a different shape without having moved.
        if let w = window, w.isKeyWindow {
            let p = convert(w.mouseLocationOutsideOfEventStream, from: nil)
            if bounds.contains(p) { cursorAt(p).set() }
        }
    }

    /// The cursor of the last `Cursor` rectangle that holds `p`, else the arrow.
    func cursorAt(_ p: NSPoint) -> NSCursor {
        for (r, shape) in cursors.reversed() where r.contains(p) { return nsCursor(shape) }
        return .arrow
    }

    func view(_ view: NSView, stringForToolTip tag: NSView.ToolTipTag, point: NSPoint, userData data: UnsafeMutableRawPointer?) -> String {
        for (r, text) in tips.reversed() where r.contains(point) { return text }
        return ""
    }
}

/// std.app.41: the AppKit cursor nearest a CSS `cursor` name; the arrow for one it does not have.
func nsCursor(_ shape: String) -> NSCursor {
    switch shape {
    case "text": return .iBeam
    case "pointer": return .pointingHand
    case "crosshair": return .crosshair
    case "grab", "move": return .openHand
    case "grabbing": return .closedHand
    case "not-allowed": return .operationNotAllowed
    case "col-resize", "ew-resize": return .resizeLeftRight
    case "row-resize", "ns-resize": return .resizeUpDown
    default: return .arrow
    }
}

/// std.app.37: the rectangle with a circular radius per corner (tl, tr, br, bl); radii that overlap on a side
/// are scaled down together, as CSS does. Built from tangent arcs, so it holds in a flipped context too.
func roundedClipPath(_ x: Double, _ y: Double, _ w: Double, _ h: Double, _ r: [Double]) -> CGPath {
    var f = 1.0
    func fit(_ a: Double, _ b: Double, _ side: Double) { if a + b > side && a + b > 0 { f = min(f, side / (a + b)) } }
    fit(r[0], r[1], w); fit(r[3], r[2], w); fit(r[0], r[3], h); fit(r[1], r[2], h)
    let tl = r[0] * f, tr = r[1] * f, br = r[2] * f, bl = r[3] * f
    let p = CGMutablePath()
    p.move(to: CGPoint(x: x + tl, y: y))
    p.addLine(to: CGPoint(x: x + w - tr, y: y))
    p.addArc(tangent1End: CGPoint(x: x + w, y: y), tangent2End: CGPoint(x: x + w, y: y + tr), radius: tr)
    p.addLine(to: CGPoint(x: x + w, y: y + h - br))
    p.addArc(tangent1End: CGPoint(x: x + w, y: y + h), tangent2End: CGPoint(x: x + w - br, y: y + h), radius: br)
    p.addLine(to: CGPoint(x: x + bl, y: y + h))
    p.addArc(tangent1End: CGPoint(x: x, y: y + h), tangent2End: CGPoint(x: x, y: y + h - bl), radius: bl)
    p.addLine(to: CGPoint(x: x, y: y + tl))
    p.addArc(tangent1End: CGPoint(x: x, y: y), tangent2End: CGPoint(x: x + tl, y: y), radius: tl)
    p.closeSubpath()
    return p
}
