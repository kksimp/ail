// Gamepads for std.gfx (std.gfx.11, ADR 0985): GameController.framework is polled
// with each drawn frame, and a `pad` event goes to the program when a pad's state
// changes. `text` is `buttons,lx,ly,rx,ry,lt,rt`; `buttons` has the bits of
// `pad_bit` (a 1, b 2, x 4, y 8, lb 16, rb 32, back 64, start 128, l3 256, r3 512,
// up 1024, down 2048, left 4096, right 8192). Sticks are -1...1 with right and up
// positive, triggers 0...1.

import Foundation
import GameController
import CoreHaptics

enum Pads {
    private static var last: [String] = []

    private static func kind(_ c: GCController?) -> String {
        let name = (c?.productCategory ?? "").lowercased()
        if name.contains("xbox") { return "xbox" }
        if name.contains("dualshock") || name.contains("dualsense") { return "playstation" }
        if name.contains("switch") || name.contains("joy-con") || name.contains("nintendo") { return "nintendo" }
        return "other"
    }

    private static var engines: [String: CHHapticEngine] = [:]

    // std.gfx.17: one engine a motor, where the pad has them; else one for both.
    static func rumble(_ n: Int, _ low: Double, _ high: Double, _ ms: Int) {
        let pads = GCController.controllers().filter { $0.extendedGamepad != nil }
        guard n >= 0, n < pads.count, let haptics = pads[n].haptics else { return }
        if haptics.supportedLocalities.contains(.leftHandle) && haptics.supportedLocalities.contains(.rightHandle) {
            play(n, haptics, .leftHandle, low, ms)
            play(n, haptics, .rightHandle, high, ms)
        } else {
            play(n, haptics, .default, max(low, high), ms)
        }
    }

    private static func play(_ n: Int, _ haptics: GCDeviceHaptics, _ locality: GCHapticsLocality, _ strength: Double, _ ms: Int) {
        let key = "\(n) \(locality.rawValue)"
        // The last one for this motor ends when its engine stops.
        engines.removeValue(forKey: key)?.stop(completionHandler: nil)
        if strength <= 0 || ms <= 0 { return }
        guard let engine = haptics.createEngine(withLocality: locality) else { return }
        do {
            try engine.start()
            let event = CHHapticEvent(eventType: .hapticContinuous, parameters: [
                CHHapticEventParameter(parameterID: .hapticIntensity, value: Float(min(strength, 1))),
            ], relativeTime: 0, duration: Double(ms) / 1000)
            let player = try engine.makePlayer(with: CHHapticPattern(events: [event], parameters: []))
            try player.start(atTime: CHHapticTimeImmediate)
            engines[key] = engine
        } catch {
            engine.stop(completionHandler: nil)
        }
    }

    private static var timer: Timer?

    // std.app.59: read 60 times a second while the app asks, surface or not. Main thread only.
    static func ask(_ on: Bool) {
        if on && timer == nil {
            let t = Timer(timeInterval: 1.0 / 60, repeats: true) { _ in poll() }
            RunLoop.main.add(t, forMode: .common)
            timer = t
        } else if !on {
            timer?.invalidate()
            timer = nil
        }
    }

    static func poll() {
        let pads = GCController.controllers().compactMap { $0.extendedGamepad }
        for (i, g) in pads.enumerated() {
            let bits: [(Bool, Int)] = [
                (g.buttonA.isPressed, 1), (g.buttonB.isPressed, 2), (g.buttonX.isPressed, 4), (g.buttonY.isPressed, 8),
                (g.leftShoulder.isPressed, 16), (g.rightShoulder.isPressed, 32),
                (g.buttonOptions?.isPressed ?? false, 64), (g.buttonMenu.isPressed, 128),
                (g.leftThumbstickButton?.isPressed ?? false, 256), (g.rightThumbstickButton?.isPressed ?? false, 512),
                (g.dpad.up.isPressed, 1024), (g.dpad.down.isPressed, 2048),
                (g.dpad.left.isPressed, 4096), (g.dpad.right.isPressed, 8192),
            ]
            let buttons = bits.reduce(0) { $0 | ($1.0 ? $1.1 : 0) }
            let state = String(format: "%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f", buttons,
                               g.leftThumbstick.xAxis.value, g.leftThumbstick.yAxis.value,
                               g.rightThumbstick.xAxis.value, g.rightThumbstick.yAxis.value,
                               g.leftTrigger.value, g.rightTrigger.value)
            if i >= last.count {
                // std.gfx.17: the kind goes before the first state.
                Outbox.shared.send("pad", ["id": String(i), "text": "kind," + kind(g.controller)])
                last.append(state)
            } else if last[i] == state {
                continue
            } else {
                last[i] = state
            }
            Outbox.shared.send("pad", ["id": String(i), "text": state])
        }
        // A pad that went away: say so once.
        while last.count > pads.count {
            let i = last.count - 1
            last.removeLast()
            Outbox.shared.send("pad", ["id": String(i), "text": ""])
        }
    }
}
