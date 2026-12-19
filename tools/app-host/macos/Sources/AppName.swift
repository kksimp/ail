// AIL_APP_NAME (kksimp/ail#2334): the app's name in the Dock and the application menu.

import Foundation

/// macOS takes the Dock name and the application menu's title from the bundle a process runs from,
/// and a running process cannot rename its bundle. So when AIL_APP_NAME is set, the host copies its
/// executable once into a bundle of that name (in ~/Library/Caches/us.voltare.ail.apphost) and runs
/// again from there, with the same arguments, environment and standard streams. Any failure leaves
/// the generic host running, under its own name.
enum AppName {
    static func relaunchIfNeeded() {
        let env = ProcessInfo.processInfo.environment
        guard let raw = env["AIL_APP_NAME"], env["AIL_APP_HOST_NAMED"] == nil else { return }
        // Launcher mode (std.app.46): the host is already the app's own bundle; a copy would leave it.
        if Bundle.main.object(forInfoDictionaryKey: "AILProgram") != nil { return }
        let name = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        // The bundle's file name: no '/' or ':', no leading '.', at most 64 characters.
        var file = String(String(name.map { $0 == "/" || $0 == ":" ? "-" : $0 }).prefix(64))
        while file.hasPrefix(".") { file.removeFirst() }
        guard !file.isEmpty, let exe = Bundle.main.executableURL else { return }
        let slug = String(name.unicodeScalars.filter { $0.isASCII && CharacterSet.alphanumerics.contains($0) }.map(Character.init))
        let fm = FileManager.default
        guard let caches = fm.urls(for: .cachesDirectory, in: .userDomainMask).first else { return }
        let app = caches.appendingPathComponent("us.voltare.ail.apphost", isDirectory: true)
            .appendingPathComponent(file + ".app", isDirectory: true)
        let macos = app.appendingPathComponent("Contents/MacOS", isDirectory: true)
        let copy = macos.appendingPathComponent(exe.lastPathComponent)
        let plist: [String: Any] = [
            "CFBundleExecutable": exe.lastPathComponent,
            "CFBundleIdentifier": "us.voltare.ail.app." + (slug.isEmpty ? "named" : slug),
            "CFBundleName": name,
            "CFBundleDisplayName": name,
            "CFBundlePackageType": "APPL",
            "CFBundleShortVersionString": "1",
            "LSMinimumSystemVersion": "13.0",
            "NSHighResolutionCapable": true,
        ]
        do {
            try fm.createDirectory(at: macos, withIntermediateDirectories: true)
            if !sameFile(exe, copy) {
                // Copy beside it, then rename: two apps starting at once never see half a file.
                let tmp = macos.appendingPathComponent(".\(exe.lastPathComponent).\(getpid())")
                try? fm.removeItem(at: tmp)
                try fm.copyItem(at: exe, to: tmp)
                guard rename(tmp.path, copy.path) == 0 else { try? fm.removeItem(at: tmp); return }
            }
            let info = app.appendingPathComponent("Contents/Info.plist")
            let data = try PropertyListSerialization.data(fromPropertyList: plist, format: .xml, options: 0)
            if (try? Data(contentsOf: info)) != data { try data.write(to: info, options: .atomic) }
        } catch {
            FileHandle.standardError.write("AIL App Host: cannot make the bundle for AIL_APP_NAME: \(error)\n".data(using: .utf8)!)
            return
        }
        setenv("AIL_APP_HOST_NAMED", "1", 1)
        var args = CommandLine.arguments
        if args.isEmpty { args = [copy.path] } else { args[0] = copy.path }
        var cargs: [UnsafeMutablePointer<CChar>?] = args.map { strdup($0) }
        cargs.append(nil)
        execv(copy.path, &cargs)
        // execv returns only on failure: carry on as the generic host.
        unsetenv("AIL_APP_HOST_NAMED")
    }

    /// The copy is current when it has the executable's size and is no older than it.
    private static func sameFile(_ a: URL, _ b: URL) -> Bool {
        let fm = FileManager.default
        guard let x = try? fm.attributesOfItem(atPath: a.path), let y = try? fm.attributesOfItem(atPath: b.path),
              let xs = x[.size] as? NSNumber, let ys = y[.size] as? NSNumber,
              let xd = x[.modificationDate] as? Date, let yd = y[.modificationDate] as? Date else { return false }
        return xs == ys && yd >= xd
    }
}
