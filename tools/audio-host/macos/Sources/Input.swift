// Streaming input for the macOS audio host (spec std.audio.15): records
// continuously from the default input at the device's own rate and channels,
// as 32-bit floats, into a buffer that `read` empties. `open_input RATE CH` ->
// `input RATE CH BT NAME`, `read` -> `dataf RATE CH [BASE64]`, `close_input` -> `ok`.
// At most a minute is kept; older sound is dropped if nobody reads. With
// `--null` no device is opened and `read` gives silence at the real-time rate.

import AVFoundation
import CoreAudio
import Foundation

final class InStream {
    let engine = AVAudioEngine()
    let lock = NSLock()
    let silent = nullMode
    var rate: Double
    var ch: Int
    var samples: [Float] = []
    var last = Date()
    var observer: NSObjectProtocol?
    static let maxSeconds = 60.0

    init?(rate: Double, ch: Int) {
        self.rate = rate
        self.ch = ch
        if silent { return }
        guard start() else { return nil }
        // A microphone plugged in or out, AirPods connected: start again on the new input.
        observer = NotificationCenter.default.addObserver(
            forName: .AVAudioEngineConfigurationChange, object: engine, queue: nil
        ) { [weak self] _ in _ = self?.start() }
    }

    /// Taps the input in its own format; false when there is no input device.
    func start() -> Bool {
        engine.stop()
        let node = engine.inputNode
        node.removeTap(onBus: 0)
        let fmt = node.outputFormat(forBus: 0)
        guard fmt.sampleRate > 0, fmt.channelCount > 0 else { return false }
        lock.lock()
        if fmt.sampleRate != rate || Int(fmt.channelCount) != ch { samples.removeAll() }
        rate = fmt.sampleRate
        ch = Int(fmt.channelCount)
        lock.unlock()
        let n = ch
        node.installTap(onBus: 0, bufferSize: 1024, format: fmt) { [weak self] buf, _ in
            guard let self, let cd = buf.floatChannelData else { return }
            let frames = Int(buf.frameLength)
            var chunk = [Float](repeating: 0, count: frames * n)
            for i in 0..<frames { for c in 0..<n { chunk[i * n + c] = cd[c][i] } }
            self.lock.lock()
            self.samples.append(contentsOf: chunk)
            let cap = Int(InStream.maxSeconds * self.rate) * n
            if self.samples.count > cap { self.samples.removeFirst(self.samples.count - cap) }
            self.lock.unlock()
        }
        do { try engine.start() } catch { return false }
        return true
    }

    /// `input RATE CH BT NAME`
    func info() -> String {
        let (name, bt) = silent ? ("silent", false) : InStream.defaultInput()
        return "input \(Int(rate)) \(ch) \(bt ? 1 : 0) \(name)"
    }

    func read() -> String {
        lock.lock()
        if silent {
            let now = Date()
            let n = min(Int(now.timeIntervalSince(last) * rate), Int(InStream.maxSeconds * rate))
            if n > 0 { samples = [Float](repeating: 0, count: n * ch); last = now }
        }
        let out = samples
        samples.removeAll(keepingCapacity: true)
        let head = "dataf \(Int(rate)) \(ch)"
        lock.unlock()
        if out.isEmpty { return head }
        var data = Data(capacity: out.count * 4)
        for v in out { withUnsafeBytes(of: v.bitPattern.littleEndian) { data.append(contentsOf: $0) } }
        return head + " " + data.base64EncodedString()
    }

    func close() {
        if let observer { NotificationCenter.default.removeObserver(observer) }
        if !silent { engine.inputNode.removeTap(onBus: 0); engine.stop() }
    }

    /// The default input device's name and whether it is Bluetooth.
    static func defaultInput() -> (String, Bool) {
        var address = AudioObjectPropertyAddress(
            mSelector: kAudioHardwarePropertyDefaultInputDevice,
            mScope: kAudioObjectPropertyScopeGlobal,
            mElement: kAudioObjectPropertyElementMain)
        var device = AudioObjectID(0)
        var size = UInt32(MemoryLayout<AudioObjectID>.size)
        guard AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject), &address, 0, nil, &size, &device) == noErr,
              device != 0 else { return ("", false) }
        var name: Unmanaged<CFString>?
        address.mSelector = kAudioObjectPropertyName
        size = UInt32(MemoryLayout<Unmanaged<CFString>?>.size)
        var text = ""
        if AudioObjectGetPropertyData(device, &address, 0, nil, &size, &name) == noErr, let name {
            text = name.takeRetainedValue() as String
        }
        var transport: UInt32 = 0
        address.mSelector = kAudioDevicePropertyTransportType
        size = UInt32(MemoryLayout<UInt32>.size)
        _ = AudioObjectGetPropertyData(device, &address, 0, nil, &size, &transport)
        let bt = transport == kAudioDeviceTransportTypeBluetooth || transport == kAudioDeviceTransportTypeBluetoothLE
        return (text.replacingOccurrences(of: "\n", with: " "), bt)
    }
}
