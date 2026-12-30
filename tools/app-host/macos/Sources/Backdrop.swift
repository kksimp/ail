// The background an app chose for its window (std.app.57, ADR 1894): what shows where nothing is drawn yet, as
// while the window grows, goes in or out of full screen, or waits for a 3D view's first picture.

import AppKit

enum Backdrop {
    /// The color, or nil for the system's own.
    private(set) static var color: NSColor?
    private static var asked: Int?
    private static var dark = false
    /// The windows that have it, so that taking it back reaches them. Main thread.
    private static let given = NSHashTable<NSWindow>.weakObjects()

    /// `"background"` of a `view` line; nil when it has none.
    static func set(_ rgb: Int?) {
        if rgb != asked {
            asked = rgb
            color = rgb.map { c in
                NSColor(srgbRed: CGFloat((c >> 16) & 0xff) / 255, green: CGFloat((c >> 8) & 0xff) / 255,
                        blue: CGFloat(c & 0xff) / 255, alpha: 1)
            }
            if let c = rgb {
                let r = 0.2126 * Double((c >> 16) & 0xff), g = 0.7152 * Double((c >> 8) & 0xff), b = 0.0722 * Double(c & 0xff)
                dark = r + g + b < 127.5
            }
            for w in given.allObjects {
                given.remove(w)
                if color == nil {
                    w.backgroundColor = .windowBackgroundColor
                    w.appearance = nil
                } else {
                    apply(w)
                }
            }
            for v in CanvasView.registry.values {
                v.gpu?.surface.layer?.backgroundColor = color?.cgColor
                v.needsDisplay = true
            }
        }
        if let w = Edge.window(nil) { apply(w) }
    }

    /// Gives `w` the color, and its controls and title bar the look that reads on it.
    static func apply(_ w: NSWindow) {
        guard let c = color, !given.contains(w) else { return }
        given.add(w)
        w.backgroundColor = c
        w.appearance = NSAppearance(named: dark ? .darkAqua : .aqua)
    }
}
