// The app's menu bar (std.app.50) and files dropped on the window (std.app.51), ADR 1665.

import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// std.app.50: a shortcut as `run` sends it (`cmd+shift+p`), as AppKit's key equivalent.
func keyEquivalent(_ key: String) -> (String, NSEvent.ModifierFlags)? {
    var rest = Substring(key)
    var mask: NSEvent.ModifierFlags = []
    let mods: [(String, NSEvent.ModifierFlags)] = [("cmd+", .command), ("ctrl+", .control), ("alt+", .option), ("shift+", .shift)]
    for (name, flag) in mods where rest.hasPrefix(name) && rest.count > name.count {
        mask.insert(flag)
        rest = rest.dropFirst(name.count)
    }
    if rest.isEmpty { return nil }
    if rest.count == 1 { return (String(rest), mask) }
    if rest.first == "f", let n = Int(rest.dropFirst()), (1...12).contains(n) {
        return (function(NSF1FunctionKey + n - 1), mask)
    }
    switch rest {
    case "enter": return ("\r", mask)
    case "tab": return ("\t", mask)
    case "backspace": return ("\u{8}", mask)
    case "escape": return ("\u{1b}", mask)
    case "delete": return (function(NSDeleteFunctionKey), mask)
    case "up": return (function(NSUpArrowFunctionKey), mask)
    case "down": return (function(NSDownArrowFunctionKey), mask)
    case "left": return (function(NSLeftArrowFunctionKey), mask)
    case "right": return (function(NSRightArrowFunctionKey), mask)
    case "home": return (function(NSHomeFunctionKey), mask)
    case "end": return (function(NSEndFunctionKey), mask)
    case "pageup": return (function(NSPageUpFunctionKey), mask)
    case "pagedown": return (function(NSPageDownFunctionKey), mask)
    default: return nil
    }
}

private func function(_ code: Int) -> String {
    UnicodeScalar(UInt32(code)).map { String(Character($0)) } ?? ""
}

/// One `entries` line of a menu (std.app.18, std.app.50) as a menu item; an item calls `action` on
/// `target` with the entry's `id` as its represented object.
func menuItem(_ e: [String: Any], target: AnyObject, action: Selector) -> NSMenuItem {
    let label = e["label"] as? String ?? ""
    switch e["kind"] as? String ?? "" {
    case "separator":
        return NSMenuItem.separator()
    case "heading":
        if #available(macOS 14.0, *) { return NSMenuItem.sectionHeader(title: label) }
        let h = NSMenuItem(title: label, action: nil, keyEquivalent: "")
        h.isEnabled = false
        return h
    default:
        let item = NSMenuItem(title: label, action: action, keyEquivalent: "")
        item.target = target
        item.representedObject = e["id"] as? String ?? ""
        item.state = (e["checked"] as? Bool ?? false) ? .on : .off
        item.isEnabled = e["enabled"] as? Bool ?? true
        if let (key, mask) = keyEquivalent(e["key"] as? String ?? "") {
            item.keyEquivalent = key
            item.keyEquivalentModifierMask = mask
        }
        return item
    }
}

/// std.app.50: the screen's menu bar while the app has menus: the application menu, a standard Edit
/// menu unless the app has its own, the app's menus, and a standard Window menu unless it has one.
/// SwiftUI owns the menu bar otherwise, and puts its own back at times: it sets another menu, or changes the items of
/// the one that is there (kksimp/ail#3185). Ours is put back then.
final class MenuBar: NSObject {
    static let shared = MenuBar()
    private var bar: NSMenu?
    /// The bar's own items and their menus, to see and undo a change made in place.
    private var items: [(NSMenuItem, NSMenu?)] = []
    private var watch: NSKeyValueObservation?
    private var checking = false
    private var repairs: [Date] = []

    func show(_ menus: [[String: Any]]) {
        if menus.isEmpty && bar == nil { return }
        let b = build(menus)
        bar = b
        items = b.items.map { ($0, $0.submenu) }
        keep()
        if watch == nil { begin() }
        settle()
    }

    /// Looks at the bar whenever something may have changed it.
    private func begin() {
        watch = NSApp.observe(\.mainMenu) { _, _ in MenuBar.shared.check() }
        let center = NotificationCenter.default
        for name in [NSMenu.didAddItemNotification, NSMenu.didRemoveItemNotification, NSMenu.didChangeItemNotification] {
            center.addObserver(forName: name, object: nil, queue: nil) { n in
                if n.object as? NSMenu === MenuBar.shared.bar { MenuBar.shared.check() }
            }
        }
        for name in [NSApplication.didFinishLaunchingNotification, NSApplication.didBecomeActiveNotification,
                     NSWindow.didBecomeMainNotification] {
            center.addObserver(forName: name, object: nil, queue: nil) { _ in MenuBar.shared.settle() }
        }
    }

    /// SwiftUI sets up its bar some time after the app starts or comes to the front, not always in a way that is
    /// announced, so look again for a while.
    private func settle() {
        for after in [0.0, 0.1, 0.5, 1.0, 2.0, 5.0] {
            DispatchQueue.main.asyncAfter(deadline: .now() + after) { MenuBar.shared.keep() }
        }
    }

    /// Looks at the bar once the change under way is over; at most once a second when it is changed again and again.
    private func check() {
        if checking { return }
        checking = true
        repairs.removeAll { $0.timeIntervalSinceNow < -1 }
        DispatchQueue.main.asyncAfter(deadline: .now() + (repairs.count < 10 ? 0 : 1)) {
            self.checking = false
            self.keep()
        }
    }

    /// Puts the app's menu bar back when something else replaced or changed it.
    func keep() {
        guard let b = bar else { return }
        let whole = b.items.count == items.count
            && zip(b.items, items).allSatisfy { $0 === $1.0 && $0.submenu === $1.1 && !$0.isHidden }
        if whole && NSApp.mainMenu === b { return }
        MenuReport.changed(whole ? "another menu" : "changed in place")
        repairs.append(Date())
        if !whole {
            for (item, menu) in items {
                // AppKit raises an exception for an item, or a menu, that is still in another place.
                if let other = item.menu, other !== b { other.removeItem(item) }
                item.isHidden = false
                if item.submenu !== menu {
                    if let holder = menu?.supermenu?.items.first(where: { $0.submenu === menu }) { holder.submenu = nil }
                    item.submenu = menu
                }
            }
            b.items = items.map { $0.0 }
        }
        if NSApp.mainMenu !== b { NSApp.mainMenu = b }
    }

    /// A shortcut without Command (`f5`, `alt+up`) that AppKit gave the focused view first.
    func takes(_ e: NSEvent) -> Bool { bar?.performKeyEquivalent(with: e) ?? false }

    private func build(_ menus: [[String: Any]]) -> NSMenu {
        let top = NSMenu()
        // A shortcut the app uses is the app's: the standard item with it goes without.
        var taken = Set<String>()
        for m in menus {
            for e in m["entries"] as? [[String: Any]] ?? [] { taken.insert(e["key"] as? String ?? "") }
        }
        func std(_ title: String, _ action: Selector, _ key: String = "", _ target: AnyObject? = nil) -> NSMenuItem {
            let item = NSMenuItem(title: title, action: action, keyEquivalent: "")
            item.target = target
            if !taken.contains(key), let (k, mask) = keyEquivalent(key) {
                item.keyEquivalent = k
                item.keyEquivalentModifierMask = mask
            }
            return item
        }
        func add(_ m: NSMenu) {
            let holder = NSMenuItem(title: m.title, action: nil, keyEquivalent: "")
            holder.submenu = m
            top.addItem(holder)
        }
        func has(_ title: String) -> Bool { menus.contains { $0["title"] as? String == title } }

        let name = Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? ProcessInfo.processInfo.processName
        let app = NSMenu(title: name)
        app.addItem(std("About \(name)", #selector(NSApplication.orderFrontStandardAboutPanel(_:))))
        app.addItem(.separator())
        if Launcher.settingsMenu {
            app.addItem(std("Settings…", #selector(settings(_:)), "cmd+,", self))
            app.addItem(.separator())
        }
        let services = NSMenu(title: "Services")
        let servicesItem = NSMenuItem(title: "Services", action: nil, keyEquivalent: "")
        servicesItem.submenu = services
        app.addItem(servicesItem)
        NSApp.servicesMenu = services
        app.addItem(.separator())
        app.addItem(std("Hide \(name)", #selector(NSApplication.hide(_:)), "cmd+h"))
        app.addItem(std("Hide Others", #selector(NSApplication.hideOtherApplications(_:)), "cmd+alt+h"))
        app.addItem(std("Show All", #selector(NSApplication.unhideAllApplications(_:))))
        app.addItem(.separator())
        app.addItem(std("Quit \(name)", #selector(NSApplication.terminate(_:)), "cmd+q"))
        add(app)

        if !has("Edit") {
            // A `Field`'s editor takes these through the responder chain; a canvas does not, so its keys reach it.
            let edit = NSMenu(title: "Edit")
            edit.addItem(std("Undo", Selector(("undo:")), "cmd+z"))
            edit.addItem(std("Redo", Selector(("redo:")), "cmd+shift+z"))
            edit.addItem(.separator())
            edit.addItem(std("Cut", #selector(NSText.cut(_:)), "cmd+x"))
            edit.addItem(std("Copy", #selector(NSText.copy(_:)), "cmd+c"))
            edit.addItem(std("Paste", #selector(NSText.paste(_:)), "cmd+v"))
            edit.addItem(std("Select All", #selector(NSText.selectAll(_:)), "cmd+a"))
            // After File, where Mac apps have it.
            let at = has("File") ? 1 : 0
            for (i, m) in menus.enumerated() {
                if i == at { add(edit) }
                addOwn(m, add)
            }
            if menus.count <= at { add(edit) }
        } else {
            for m in menus { addOwn(m, add) }
        }

        if !has("Window") {
            let win = NSMenu(title: "Window")
            win.addItem(std("Minimize", #selector(NSWindow.performMiniaturize(_:)), "cmd+m"))
            win.addItem(std("Zoom", #selector(NSWindow.performZoom(_:))))
            win.addItem(.separator())
            win.addItem(std("Bring All to Front", #selector(NSApplication.arrangeInFront(_:))))
            let holder = NSMenuItem(title: "Window", action: nil, keyEquivalent: "")
            holder.submenu = win
            // Help stays last.
            let last = top.numberOfItems
            let help = last > 1 && top.item(at: last - 1)?.submenu?.title == "Help"
            top.insertItem(holder, at: help ? last - 1 : last)
            NSApp.windowsMenu = win
        }
        return top
    }

    private func addOwn(_ m: [String: Any], _ add: (NSMenu) -> Void) {
        let menu = NSMenu(title: m["title"] as? String ?? "")
        menu.autoenablesItems = false
        for e in m["entries"] as? [[String: Any]] ?? [] {
            menu.addItem(menuItem(e, target: self, action: #selector(choose(_:))))
        }
        add(menu)
    }

    /// A choice from the app's menus: the `popup` event of std.app.50. While a `Field` is being edited,
    /// the shortcuts of Cut, Copy, Paste and Select All act on it, as the user expects.
    @objc func choose(_ sender: NSMenuItem) {
        if sender.keyEquivalentModifierMask == .command, let text = NSApp.keyWindow?.firstResponder as? NSText {
            switch sender.keyEquivalent {
            case "x": text.cut(nil); return
            case "c": text.copy(nil); return
            case "v": text.paste(nil); return
            case "a": text.selectAll(nil); return
            default: break
            }
        }
        Outbox.shared.send("popup", ["id": "menubar", "text": sender.representedObject as? String ?? ""])
    }

    @objc func settings(_ sender: NSMenuItem) {
        Outbox.shared.send("key", ["id": Model.shared.focus, "text": ",", "meta": true,
                                   "ctrl": false, "alt": false, "shift": false])
    }
}

/// For menu-check.sh: `AIL_APP_MENU_REPORT=FILE` appends what the menu bar holds twice a second for 12 seconds, and
/// each repair, then quits.
enum MenuReport {
    static let path = ProcessInfo.processInfo.environment["AIL_APP_MENU_REPORT"] ?? ""
    private static let start = Date()

    static func titles() -> String {
        (NSApp.mainMenu?.items ?? []).map { i in
            let keys = (i.submenu?.items ?? []).filter { !$0.keyEquivalent.isEmpty }.count
            return "\(i.submenu?.title ?? i.title)(\(keys))"
        }.joined(separator: " ")
    }

    static func begin() {
        if path.isEmpty { return }
        for i in 0..<24 {
            DispatchQueue.main.asyncAfter(deadline: .now() + Double(i) / 2) {
                line("bar \(NSApp.isActive ? "front" : "back") \(titles())")
            }
        }
        DispatchQueue.main.asyncAfter(deadline: .now() + 12) { NSApp.terminate(nil) }
    }

    static func changed(_ how: String) {
        if !path.isEmpty { line("repair (\(how)) \(titles())") }
    }

    private static func line(_ s: String) {
        let text = String(format: "%5.1f ", Date().timeIntervalSince(start)) + s + "\n"
        if !FileManager.default.fileExists(atPath: path) { FileManager.default.createFile(atPath: path, contents: nil) }
        guard let f = FileHandle(forWritingAtPath: path) else { return }
        f.seekToEndOfFile()
        f.write(Data(text.utf8))
        try? f.close()
    }
}

/// std.app.51: whether the app takes dropped files (the `view` line's `drops`), and the `open` event of each.
enum Drops {
    static var enabled = false
    static var types: [UTType] { enabled ? [.fileURL] : [] }

    static func set(_ on: Bool) {
        if on == enabled { return }
        enabled = on
        for v in CanvasView.registry.values { v.dropsChanged() }
    }

    /// One `open` per file, in the order they were dragged; the drop brings the app to the front.
    static func send(_ urls: [URL], id: String, x: Double, y: Double) {
        for u in urls where u.isFileURL {
            // A file reference URL (`file:///.file/id=...`) has no path a program can use.
            let path = ((u as NSURL).filePathURL ?? u).path
            Outbox.shared.send("open", ["id": id, "text": path, "x": x, "y": y])
        }
        NSApp.activate(ignoringOtherApps: true)
    }

    /// Files dropped on the window outside every canvas (SwiftUI's own drop): no `id`, at 0, 0.
    static func take(_ providers: [NSItemProvider]) -> Bool {
        if !enabled { return false }
        var urls = [URL?](repeating: nil, count: providers.count)
        let lock = NSLock()
        let group = DispatchGroup()
        for (i, p) in providers.enumerated() {
            group.enter()
            _ = p.loadObject(ofClass: URL.self) { u, _ in
                lock.lock()
                urls[i] = u
                lock.unlock()
                group.leave()
            }
        }
        group.notify(queue: .main) { send(urls.compactMap { $0 }, id: "", x: 0, y: 0) }
        return true
    }
}
