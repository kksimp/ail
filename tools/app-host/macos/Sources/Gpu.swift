// std.gfx3d.9 (ADR 1692): the program renders 3D on the GPU into an IOSurface
// and sends its number; the host sets it as the contents of a layer under the
// canvas's ops, so no pixel is copied by either process. Each shown frame is
// answered by a `vsync` event at the display's next refresh.

import AppKit
import CoreVideo
import Darwin
import IOSurface

// The bootstrap server's check-in, which Swift's Darwin module does not name.
@_silgen_name("bootstrap_check_in")
private func bootstrapCheckIn(_ bootstrap: mach_port_t, _ name: UnsafePointer<CChar>, _ port: UnsafeMutablePointer<mach_port_t>) -> kern_return_t

/// The layer that shows the program's surface. Events go to the canvas.
final class GpuView: NSView {
    override init(frame: NSRect) {
        super.init(frame: frame)
        // The layer is ours (set before wantsLayer), so AppKit never redraws over the surface.
        layer = CALayer()
        wantsLayer = true
        layer?.contentsGravity = .resize
        layer?.isOpaque = true
        layer?.backgroundColor = Backdrop.color?.cgColor // std.app.57: until the first picture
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

    /// The ports programs' views send their surfaces to (std.gfx3d.9), one for
    /// each view. Main thread.
    private static var inboxes: [mach_port_t] = []

    /// `{"t":"gpuport","id":I,"name":S}`: called on the reader thread. An
    /// IOSurface made by another process is reached through a Mach port it
    /// sends, so take one under the program's name and say when it is ready.
    static func listen(_ obj: [String: Any]) {
        let id = obj["id"] as? String ?? ""
        let name = obj["name"] as? String ?? ""
        DispatchQueue.main.async {
            var bootstrap: mach_port_t = 0
            var port: mach_port_t = 0
            // TASK_BOOTSTRAP_PORT is 4.
            var result = task_get_special_port(mach_task_self_, 4, &bootstrap)
            if result == KERN_SUCCESS { result = name.withCString { bootstrapCheckIn(bootstrap, $0, &port) } }
            if result == KERN_SUCCESS {
                // The program sends every surface before any is taken. MACH_PORT_LIMITS_INFO is 1.
                var limit: Int32 = 16
                trace("queue limit \(limit): \(mach_port_set_attributes(mach_task_self_, port, 1, &limit, 1))")
            }
            trace("receiving under \(name): \(result)")
            if result == KERN_SUCCESS { inboxes.append(port) }
            Outbox.shared.send("vsync", ["id": id, "dx": 0.0, "text": result == KERN_SUCCESS ? "port" : "nosurface"])
        }
    }

    /// Takes in every surface the program has sent. They are queued before the
    /// line that names them is written, so none has to be waited for.
    private static func receive() {
        for inbox in inboxes { drain(inbox) }
    }

    private static func drain(_ inbox: mach_port_t) {
        let buffer = UnsafeMutableRawPointer.allocate(byteCount: 128, alignment: 8)
        defer { buffer.deallocate() }
        while true {
            buffer.initializeMemory(as: UInt8.self, repeating: 0, count: 128)
            // MACH_RCV_MSG 2 and MACH_RCV_TIMEOUT 0x100, with no wait.
            let header = buffer.bindMemory(to: mach_msg_header_t.self, capacity: 1)
            if mach_msg(header, 0x102, 0, 128, inbox, 0, 0) != KERN_SUCCESS { return }
            let number = buffer.load(fromByteOffset: 20, as: UInt32.self)
            let port = buffer.load(fromByteOffset: 28, as: UInt32.self)
            if let ref = IOSurfaceLookupFromMachPort(port) {
                surfaces[number] = unsafeBitCast(ref, to: IOSurface.self)
                trace("surface \(number): received")
            } else {
                trace("surface \(number): its port names no surface")
            }
            mach_port_deallocate(mach_task_self_, port)
        }
    }

    /// `{"t":"gpu","id":I,"surface":N}`: called on the reader thread.
    static func present(_ obj: [String: Any]) {
        let id = obj["id"] as? String ?? ""
        let number = (obj["surface"] as? NSNumber)?.uint32Value ?? 0
        DispatchQueue.main.async { show(id, number) }
    }

    /// `{"t":"viewoff","id":I,"surfaces":[N,...]}`: called on the reader thread.
    /// Lets go of the program's old surfaces and of the views under the ops. With `"keep":true` the view
    /// comes back at another size: the layer holds its last picture, stretched over the canvas, until
    /// the first one of the new size takes its place (ADR 1902).
    static func off(_ obj: [String: Any]) {
        let id = obj["id"] as? String ?? ""
        let numbers = (obj["surfaces"] as? [NSNumber] ?? []).map { $0.uint32Value }
        let keep = obj["keep"] as? Bool ?? false
        DispatchQueue.main.async {
            // The old ones go first: macOS gives a new surface the number of one that is gone, and the
            // program has sent its new surfaces before this line, so taking them in first threw them away.
            for n in numbers { surfaces[n] = nil }
            receive()
            if keep { forget(id) } else { uncover(id) }
        }
    }

    /// A `surface` line for canvas `id` (std.gfx.8): the program copies its frames from now on, as it
    /// does after "nosurface". The views of the direct route lay over them and the canvas left its
    /// drawing to them, so the picture stood still. Called on the reader thread.
    static func copied(_ id: String) {
        DispatchQueue.main.async { uncover(id) }
    }

    /// No frame of canvas `id` waits to be shown or answered any more. Main thread.
    private static func forget(_ id: String) {
        waiting[id] = nil
        early[id] = nil
        last[id] = nil
    }

    /// Takes the views of the direct route off canvas `id`, which draws for itself again. Main thread.
    private static func uncover(_ id: String) {
        forget(id)
        guard let canvas = CanvasView.registry[id], let views = canvas.gpu else { return }
        views.surface.layer?.contents = nil
        views.surface.removeFromSuperview()
        views.ops.removeFromSuperview()
        canvas.gpu = nil
        canvas.needsDisplay = true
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

    /// `AIL_3D_TEST_LOSE=N`: the Nth frame is treated as one whose surface never came, to check that
    /// the copied frames that follow are shown.
    private static var lose = Int(ProcessInfo.processInfo.environment["AIL_3D_TEST_LOSE"] ?? "") ?? 0

    private static func show(_ id: String, _ number: UInt32) {
        if surfaces[number] == nil { receive() }
        if lose > 0 {
            lose -= 1
            if lose == 0 { surfaces[number] = nil }
        }
        if surfaces[number] == nil {
            trace("surface \(number): never received")
            // The program then copies its frames instead.
            Outbox.shared.send("vsync", ["id": id, "dx": 0.0, "text": "nosurface"])
            return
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
