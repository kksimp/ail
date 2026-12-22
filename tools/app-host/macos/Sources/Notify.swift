import AppKit
import UserNotifications

/// std.app.45: system notifications through UNUserNotificationCenter, as the
/// Swift Lyric Studio's Notifier does. They need the host to run from its
/// `.app` bundle; run any other way, the host says it can't (`start`'s
/// `notify` is false) and only beeps.
enum Notify {
    static var available: Bool { Bundle.main.bundleURL.pathExtension == "app" }

    /// macOS shows no banner for the app in front unless its delegate says to; the center
    /// keeps only a weak reference, so the delegate lives here.
    final class InFront: NSObject, UNUserNotificationCenterDelegate {
        func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification,
                                    withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
            completionHandler([.banner, .sound])
        }
    }
    static let inFront = InFront()

    /// Called once, when the host has launched.
    static func begin() {
        guard available else { return }
        UNUserNotificationCenter.current().delegate = inFront
    }

    static func ask() {
        guard available else { return }
        UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound]) { _, _ in }
    }

    static func post(title: String, body: String) {
        guard available else { NSSound.beep(); return }
        let c = UNMutableNotificationContent()
        c.title = title
        c.body = body
        c.sound = .default
        UNUserNotificationCenter.current().add(UNNotificationRequest(identifier: UUID().uuidString, content: c, trigger: nil))
        NSApp.requestUserAttention(.informationalRequest)
    }
}
