// The generic SwiftUI host for std.app (ADR 0838): draws whatever view tree
// the AIL program sends and reports what the user does. It knows nothing
// about any one app.

import AppKit
import SwiftUI

/// The latest view from the program.
final class Model: ObservableObject {
    /// The one model: the AppDelegate starts the reader before any window exists.
    static let shared = Model()
    @Published var title = ProcessInfo.processInfo.environment["AIL_APP_NAME"].flatMap { $0.isEmpty ? nil : $0 } ?? "AIL"
    @Published var focus = ""
    @Published var tree: Node = .label("")
    @Published var started = false
    /// What each field shows: the user's typing, until the program sends a
    /// different value than it sent last time.
    var fieldText: [String: String] = [:]
    var lastSent: [String: String] = [:]

    func show(title: String, focus: String, tree: Node) {
        self.title = title
        self.focus = focus
        sync(tree)
        self.tree = tree
        Edge.apply(self)
        Edge.own?.title = title
        MenuBar.shared.keep()
        Shot.arm()
        if !started {
            started = true
            WindowSize.applyRequest()
            var f = Edge.insets(Edge.window(nil))
            f["sans_line"] = sansLine()
            f["notify"] = Notify.available
            Outbox.shared.send("start", f)
            Appearance.begin()
        }
    }

    /// True when the tree has a canvas that fills the window: the app draws
    /// its own chrome, so the host adds no frame and no gaps (ADR 0888, as
    /// the Windows host does).
    static func edge(_ n: Node) -> Bool {
        switch n {
        case let .canvas(_, w, h, _): return w <= 0 || h <= 0
        case let .column(kids), let .row(kids): return kids.contains(where: edge)
        default: return false
        }
    }

    private func sync(_ n: Node) {
        switch n {
        case let .field(id, value, _):
            if lastSent[id] != value {
                lastSent[id] = value
                fieldText[id] = value
            }
        case let .column(kids), let .row(kids): kids.forEach(sync)
        default: break
        }
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ n: Notification) {
        NSApp.setActivationPolicy(.regular)
        // SwiftUI may install its own open-documents handler while launching: take it back.
        applicationWillFinishLaunching(n)
        // AIL_APP_ICON names a PNG for the Dock icon (run.sh sets it for Garlic).
        if let path = ProcessInfo.processInfo.environment["AIL_APP_ICON"], let img = NSImage(contentsOfFile: path) {
            NSApp.applicationIconImage = img
        }
        Notify.begin()
        MenuReport.begin()
        NSApp.activate(ignoringOtherApps: true)
        // The program's first view must not wait for a window: on some systems (macOS 27) the
        // SwiftUI scene opens none, and the reader would never start. Read now, and open a window
        // ourselves if SwiftUI has not shown one after a moment.
        // Launcher mode (std.app.46): a bundle's own executable starts its program first and
        // reads once the program's relay has connected.
        if !Launcher.start(ready: { startReader() }) {
            startReader()
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.5) {
            if !NSApp.windows.contains(where: { $0.isVisible && $0.contentView != nil }) {
                openFallbackWindow()
            }
        }
        // A window restored from another display's position can open off screen.
        DispatchQueue.main.async {
            for w in NSApp.windows where !(NSScreen.screens.contains { $0.visibleFrame.intersects(w.frame) }) {
                w.center()
            }
        }
    }
    func applicationShouldTerminateAfterLastWindowClosed(_ app: NSApplication) -> Bool { true }
    /// std.app.46: files Finder (or `open`, or a drop on the Dock icon) gives the app, one `open`
    /// event each, its `text` the path. The open-documents Apple Event is taken here, before
    /// AppKit hands it to SwiftUI, which would open a second window for it.
    func applicationWillFinishLaunching(_ n: Notification) {
        NSAppleEventManager.shared().setEventHandler(
            self, andSelector: #selector(openDocuments(_:reply:)),
            forEventClass: AEEventClass(kCoreEventClass), andEventID: AEEventID(kAEOpenDocuments))
    }
    /// A file that comes while AppKit's own handler is still installed (a cold launch: AppKit
    /// installs it after `applicationWillFinishLaunching`, and the launch's file arrives before
    /// `applicationDidFinishLaunching` takes the event back).
    func application(_ app: NSApplication, open urls: [URL]) {
        for u in urls where u.isFileURL {
            Outbox.shared.send("open", ["text": u.path])
        }
    }
    @objc func openDocuments(_ event: NSAppleEventDescriptor, reply: NSAppleEventDescriptor) {
        guard let direct = event.paramDescriptor(forKeyword: keyDirectObject) else { return }
        // A list of files, or one file on its own.
        let items = direct.numberOfItems > 0 ? (1...direct.numberOfItems).compactMap { direct.atIndex($0) } : [direct]
        for d in items {
            // An alias, a bookmark or a file URL: AppKit's own coercion reads every form.
            guard let u = d.fileURLValue ?? d.coerce(toDescriptorType: typeFileURL)?.fileURLValue,
                  u.isFileURL else { continue }
            Outbox.shared.send("open", ["text": u.path])
        }
    }
    func applicationWillTerminate(_ n: Notification) {
        Outbox.shared.send("close")
        Thread.sleep(forTimeInterval: 0.05)
    }
}

/// Starts the stdin reader once, whichever comes first: the delegate or a window's root.
func startReader() {
    if Reader.started || Launcher.waiting { return }
    Reader.started = true
    readViews(onView: { Model.shared.show(title: $0, focus: $1, tree: $2) },
              onEnd: { NSApp.terminate(nil) })
}

/// A plain window holding the same root, for when the SwiftUI scene opens none.
func openFallbackWindow() {
    let win = NSWindow(contentRect: NSRect(x: 0, y: 0, width: WindowSize.initial.0, height: WindowSize.initial.1),
                       styleMask: [.titled, .closable, .miniaturizable, .resizable],
                       backing: .buffered, defer: false)
    win.title = Model.shared.title
    win.minSize = NSSize(width: 320, height: 200)
    win.isReleasedWhenClosed = false
    let hosting = NSHostingView(rootView: Root(model: Model.shared))
    hosting.autoresizingMask = [.width, .height]
    win.contentView = WindowSize.contained(hosting)
    Backdrop.apply(win)
    win.center()
    Edge.own = win
    win.makeKeyAndOrderFront(nil)
    NSApp.activate(ignoringOtherApps: true)
    FileHandle.standardError.write("AIL App Host: opened a window of its own (the SwiftUI scene showed none)\n".data(using: .utf8)!)
}

@main
struct HostApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) var delegate
    @StateObject private var model = Model.shared

    init() {
        // A check that the program starts at all (a signed one, tools/release/package.sh): before any window exists.
        if CommandLine.arguments.contains("--check") { print("ready"); exit(0) }
        AppName.relaunchIfNeeded() // AIL_APP_NAME: run again from a bundle of that name (kksimp/ail#2334)
    }

    var body: some Scene {
        WindowGroup {
            Root(model: model)
                .frame(minWidth: 320, minHeight: 200)
                .navigationTitle(model.title)
                .onAppear { startReader() }
        }
        .defaultSize(width: CGFloat(WindowSize.initial.0), height: CGFloat(WindowSize.initial.1))
        .commands {
            // std.app.46: `AILSettingsMenu` in the bundle's Info.plist puts Settings… (⌘,) in the
            // application menu, as macOS apps have it; choosing it sends the app the ⌘, key.
            CommandGroup(replacing: .appSettings) {
                if Launcher.settingsMenu {
                    Button("Settings…") {
                        Outbox.shared.send("key", ["id": Model.shared.focus, "text": ",", "meta": true,
                                                   "ctrl": false, "alt": false, "shift": false])
                    }
                    .keyboardShortcut(",", modifiers: .command)
                }
            }
        }
    }
}

/// The stdin reader runs once, whichever window's root appears first.
enum Reader {
    static var started = false
}

struct Root: View {
    @ObservedObject var model: Model
    @FocusState private var focused: String?

    var body: some View {
        let edge = Model.edge(model.tree)
        NodeView(node: model.tree, model: model, focused: $focused, gap: edge ? 0 : 6)
            .padding(edge ? 0 : 8)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            // std.app.25: in edge mode the tree reaches under the (transparent) title bar,
            // which SwiftUI otherwise keeps clear as a safe area.
            .ignoresSafeArea(.container, edges: Edge.wanted ? .top : [])
            // std.app.51: files dropped outside every canvas; a canvas takes its own.
            .onDrop(of: Drops.types, isTargeted: nil) { Drops.take($0) }
            .onChange(of: model.focus) { id in
                if id.isEmpty { return }
                // std.app.4: a canvas named by `focus` takes the keys (its view
                // may still be building, so ask again on the next turn).
                if let c = CanvasView.registry[id] {
                    c.window?.makeFirstResponder(c)
                } else {
                    focused = id
                    DispatchQueue.main.async {
                        if let c = CanvasView.registry[id] { c.window?.makeFirstResponder(c) }
                    }
                }
            }
    }
}

struct NodeView: View {
    let node: Node
    @ObservedObject var model: Model
    var focused: FocusState<String?>.Binding
    /// The space between a column's or row's children.
    var gap: CGFloat = 6

    var body: some View {
        switch node {
        case let .label(s):
            Text(s).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
        case let .button(id, label):
            Button(label) { Outbox.shared.send("press", ["id": id]) }
        case let .field(id, _, hint):
            TextField(hint, text: Binding(
                get: { model.fieldText[id] ?? "" },
                set: { v in
                    model.fieldText[id] = v
                    Outbox.shared.send("edit", ["id": id, "text": v])
                }))
                .textFieldStyle(.roundedBorder)
                .focused(focused, equals: id)
                .onSubmit { Outbox.shared.send("submit", ["id": id]) }
        case let .toggle(id, label, on):
            Toggle(label, isOn: Binding(
                get: { on },
                set: { v in Outbox.shared.send("toggle", ["id": id, "text": v ? "on" : "off"]) }))
        case let .column(kids):
            VStack(alignment: .leading, spacing: gap) {
                ForEach(Array(kids.enumerated()), id: \.offset) { _, k in NodeView(node: k, model: model, focused: focused, gap: gap) }
            }
        case let .row(kids):
            HStack(spacing: gap) {
                ForEach(Array(kids.enumerated()), id: \.offset) { _, k in NodeView(node: k, model: model, focused: focused, gap: gap) }
            }
        case .spacer:
            Spacer()
        case let .canvas(id, w, h, ops):
            CanvasRep(id: id, ops: ops)
                .frame(width: w > 0 ? w : nil, height: h > 0 ? h : nil)
                .frame(maxWidth: w > 0 ? nil : .infinity, maxHeight: h > 0 ? nil : .infinity)
        }
    }
}
