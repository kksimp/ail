// std.gfx3d.9 (ADR 1692): the program renders 3D on the GPU into an IOSurface
// and sends its number; the host sets it as the contents of a layer under the
// canvas's ops, so no pixel is copied by either process. Each shown frame is
// answered by a `vsync` event at the display's next refresh.

import AppKit
import CoreVideo
import IOSurface

/// The layer that shows the program's surface. Events go to the canvas.
final class GpuView: NSView {
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.contentsGravity = .resize
        layer?.isOpaque = true
    }
    required init?(coder: NSCoder) { nil }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
}

/// The canvas's ops, drawn over the 3D picture with a clear background.
final class OpsView: NSView {
    weak var canvas: CanvasView?
    override var isFlipped: Bool { true }
    override var isOpaque: Bool { false }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override func draw(_ dirty: NSRect) {
        guard let g = NSGraphicsContext.current?.cgContext else { return }
        canvas?.paint(g)
    }
}

enum GpuSurfaces {
    private static var surfaces: [UInt32: IOSurface] = [:]
    private static var last: [String: Date] = [:]
    /// Canvas id to surface number: frames waiting for the next refresh.
    private static var waiting: [String: UInt32] = [:]
    private static var link: CVDisplayLink?

    /// `{"t":"gpu","id":I,"surface":N}`: called on the reader thread.
    static func present(_ obj: [String: Any]) {
        let id = obj["id"] as? String ?? ""
        let number = (obj["surface"] as? NSNumber)?.uint32Value ?? 0
        DispatchQueue.main.async { show(id, number) }
    }

    private static func show(_ id: String, _ number: UInt32) {
        guard let canvas = CanvasView.registry[id] else { return }
        if surfaces[number] == nil {
            guard let ref = IOSurfaceLookup(number) else {
                FileHandle.standardError.write("AIL App Host: cannot find the GPU surface\n".data(using: .utf8)!)
                return
            }
            surfaces[number] = unsafeBitCast(ref, to: IOSurface.self)
        }
        if canvas.gpu == nil {
            let surface = GpuView(frame: canvas.bounds)
            let ops = OpsView(frame: canvas.bounds)
            ops.canvas = canvas
            surface.autoresizingMask = [.width, .height]
            ops.autoresizingMask = [.width, .height]
            canvas.addSubview(surface)
            canvas.addSubview(ops)
            canvas.gpu = (surface, ops)
            canvas.window?.makeFirstResponder(canvas)
        }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        canvas.gpu?.surface.layer?.contents = surfaces[number]
        CATransaction.commit()
        waiting[id] = number
        start()
    }

    private static func start() {
        if link != nil { return }
        CVDisplayLinkCreateWithActiveCGDisplays(&link)
        guard let l = link else { return }
        CVDisplayLinkSetOutputHandler(l) { _, _, _, _, _ in
            DispatchQueue.main.async { refresh() }
            return kCVReturnSuccess
        }
        CVDisplayLinkStart(l)
    }

    private static func refresh() {
        let now = Date()
        for (id, number) in waiting {
            let dt = now.timeIntervalSince(last[id] ?? now)
            last[id] = now
            Pads.poll()
            Outbox.shared.send("vsync", ["id": id, "dx": dt, "text": String(number)])
        }
        waiting.removeAll()
    }
}
