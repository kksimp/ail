// Whether macOS lets this app record (spec std.audio.15). The answer belongs to the app the host was started from:
// the bundle the host is in, or the terminal. A blocked microphone can also look like a silent one, or like none.

import AVFoundation
import Foundation

/// How long an open waits for the person to answer the system's question.
let accessSeconds = 30.0

/// Nil when recording is allowed; else the host's reply. The first time it asks the person and waits for the answer.
func inputRefusal() -> String? {
    switch AVCaptureDevice.authorizationStatus(for: .audio) {
    case .authorized: return nil
    case .notDetermined: break
    case .restricted: return "error input not allowed: this Mac's settings don't let apps record"
    default: return "error input not allowed: turn it on in System Settings, Privacy & Security, Microphone"
    }
    // macOS ends a program that asks from an app that doesn't say why it records.
    if Bundle.main.bundlePath.hasSuffix(".app"), Bundle.main.object(forInfoDictionaryKey: "NSMicrophoneUsageDescription") == nil {
        return "error input not allowed: the app doesn't say why it records (NSMicrophoneUsageDescription in Info.plist; `microphone` in ail.pkg writes it)"
    }
    let answered = DispatchSemaphore(value: 0)
    AVCaptureDevice.requestAccess(for: .audio) { _ in answered.signal() }
    _ = answered.wait(timeout: .now() + accessSeconds)
    switch AVCaptureDevice.authorizationStatus(for: .audio) {
    case .authorized: return nil
    case .notDetermined: return "error input not allowed: macOS asked, and nobody has answered yet"
    default: return "error input not allowed: the person said no; System Settings, Privacy & Security, Microphone changes it"
    }
}
