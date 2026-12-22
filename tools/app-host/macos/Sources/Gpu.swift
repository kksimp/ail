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
        // The layer is ours (set before wantsLayer), so AppKit never redraws over the surface.
        layer = CALayer()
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

    /// Frames whose canvas is not on screen yet: SwiftUI makes the view some time
    /// after the line that asked for it, and a frame must not be lost meanwhile.
    private static var early: [String: UInt32] = [:]

    /// `AIL_3D_TRACE=FILE`: what happened to each new surface, for tools/job3d/job.sh.
    private static func trace(_ text: String) {
        guard let path = ProcessInfo.processInfo.environment["AIL_3D_TRACE"] else { return }
        if !FileManager.default.fileExists(atPath: path) { FileManager.default.createFile(atPath: path, contents: nil) }
        guard let f = FileHandle(forWritingAtPath: path) else { return }
        f.seekToEndOfFile()
        f.write((text + "\n").data(using: .utf8)!)
        try? f.close()
    }

    private static func show(_ id: String, _ number: UInt32) {
        if surfaces[number] == nil {
            guard let ref = IOSurfaceLookup(number) else {
                trace("surface \(number): not found")
                // The program then copies its frames instead.
                Outbox.shared.send("vsync", ["id": id, "dx": 0.0, "text": "nosurface"])
                return
            }
            surfaces[number] = unsafeBitCast(ref, to: IOSurface.self)
            trace("surface \(number): found")
        }
        if !attach(id, number) {
            trace("surface \(number): no canvas \(id) yet")
            early[id] = number
        }
        start()
    }

    /// Puts surface `number` under the ops of canvas `id`, when that is on screen.
    private static func attach(_ id: String, _ number: UInt32) -> Bool {
        guard let canvas = CanvasView.registry[id], canvas.window != nil else { return false }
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
            canvas.needsDisplay = true
            trace("canvas \(id): \(Int(canvas.bounds.width))x\(Int(canvas.bounds.height))")
        }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        canvas.gpu?.surface.layer?.contents = surfaces[number]
        CATransaction.commit()
        early[id] = nil
        waiting[id] = number
        return true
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
        for (id, number) in early { _ = attach(id, number) }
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
