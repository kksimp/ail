// A MacBook with its lid closed (spec std.audio.15, kksimp/ail#3169): the hardware cuts the built-in microphone off, and
// opening it then waits without end. The host looks first, says so, and names another input that is connected.

import CoreAudio
import Foundation
import IOKit

enum Lid {
    /// The host's reply when the default input is the MacBook's own microphone and the lid is closed; else nil.
    static func refusal() -> String? {
        let device = Lid.defaultInput()
        guard device != 0, isOwn(device), isClosed() else { return nil }
        return Lid.text(others: others(than: device))
    }

    static func text(others: [String]) -> String {
        let off = "error the MacBook's own microphone is off while the lid is closed"
        if others.isEmpty { return "\(off); open the lid or connect another microphone" }
        return "\(off); open the lid, or choose \(others.joined(separator: " or ")) in System Settings, Sound, Input"
    }

    /// Whether this is a laptop with its lid closed.
    static func isClosed() -> Bool {
        let power = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("IOPMrootDomain"))
        guard power != 0 else { return false }
        defer { IOObjectRelease(power) }
        let state = IORegistryEntryCreateCFProperty(power, "AppleClamshellState" as CFString, kCFAllocatorDefault, 0)
        return state?.takeRetainedValue() as? Bool ?? false
    }

    /// Whether the default input is the microphone in the MacBook itself.
    static func ownIsChosen() -> Bool { isOwn(defaultInput()) }

    /// A headset on the audio jack is a built-in device too, and works with the lid closed.
    private static func isOwn(_ device: AudioObjectID) -> Bool {
        transport(device) == kAudioDeviceTransportTypeBuiltIn
            && (text(device, kAudioDevicePropertyDeviceUID) == "BuiltInMicrophoneDevice"
                || word(device, kAudioDevicePropertyDataSource, kAudioObjectPropertyScopeInput) == 0x696D_6963) // 'imic'
    }

    private static func address(_ selector: AudioObjectPropertySelector,
                                _ scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(mSelector: selector, mScope: scope, mElement: kAudioObjectPropertyElementMain)
    }

    private static func word(_ object: AudioObjectID, _ selector: AudioObjectPropertySelector,
                             _ scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal) -> UInt32 {
        var at = address(selector, scope)
        var value: UInt32 = 0
        var size = UInt32(MemoryLayout<UInt32>.size)
        return AudioObjectGetPropertyData(object, &at, 0, nil, &size, &value) == noErr ? value : 0
    }

    private static func defaultInput() -> AudioObjectID {
        word(AudioObjectID(kAudioObjectSystemObject), kAudioHardwarePropertyDefaultInputDevice)
    }

    private static func transport(_ device: AudioObjectID) -> UInt32 { word(device, kAudioDevicePropertyTransportType) }

    /// The names of the other microphones: not a virtual device, nor one made of others.
    private static func others(than chosen: AudioObjectID) -> [String] {
        var at = address(kAudioHardwarePropertyDevices)
        let system = AudioObjectID(kAudioObjectSystemObject)
        var size: UInt32 = 0
        guard AudioObjectGetPropertyDataSize(system, &at, 0, nil, &size) == noErr, size > 0 else { return [] }
        var devices = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
        guard AudioObjectGetPropertyData(system, &at, 0, nil, &size, &devices) == noErr else { return [] }
        let made = [kAudioDeviceTransportTypeVirtual, kAudioDeviceTransportTypeAggregate, kAudioDeviceTransportTypeAutoAggregate]
        return devices.filter { $0 != 0 && $0 != chosen && !isOwn($0) && !made.contains(transport($0)) && records($0) }
            .map { text($0, kAudioObjectPropertyName) }.filter { !$0.isEmpty }
    }

    /// Whether the device has a stream of input.
    private static func records(_ device: AudioObjectID) -> Bool {
        var at = address(kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput)
        var size: UInt32 = 0
        return AudioObjectGetPropertyDataSize(device, &at, 0, nil, &size) == noErr && size > 0
    }

    private static func text(_ device: AudioObjectID, _ selector: AudioObjectPropertySelector) -> String {
        var at = address(selector)
        var name: Unmanaged<CFString>?
        var size = UInt32(MemoryLayout<Unmanaged<CFString>?>.size)
        guard AudioObjectGetPropertyData(device, &at, 0, nil, &size, &name) == noErr, let name else { return "" }
        return (name.takeRetainedValue() as String).replacingOccurrences(of: "\n", with: " ")
    }
}
