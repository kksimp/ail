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
/// SwiftUI owns the menu bar otherwise, and puts its own back at times, so ours is set again then.
final class MenuBar: NSObject {
    static let shared = MenuBar()
    private var bar: NSMenu?
    private var watch: NSKeyValueObservation?

    func show(_ menus: [[String: Any]]) {
        if menus.isEmpty && bar == nil { return }
        bar = build(menus)
        keep()
        if watch == nil {
            watch = NSApp.observe(\.mainMenu) { _, _ in
                DispatchQueue.main.async { MenuBar.shared.keep() }
            }
        }
    }

    /// Puts the app's menu bar back when something else replaced it.
    func keep() {
        if let b = bar, NSApp.mainMenu !== b { NSApp.mainMenu = b }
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
