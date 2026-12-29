// The std.audio host for macOS (spec std.audio.9-10, ADR 0949): plays and
// records through AVAudioEngine, which sits on CoreAudio. One text line in,
// one line out: `play RATE CH BASE64` -> `done`, `rec MS RATE CH` ->
// `data RATE CH BASE64`; streaming (std.audio.12): `open_stream RATE CH` -> `ok`,
// `write BASE64`, `clock`, `pause`, `resume`, `flush` -> `played N buffered M`,
// `close_stream` -> `ok`. Audio is little-endian 16-bit PCM, interleaved;
// `writef BASE64` queues 32-bit floats (std.audio.13). The status line ends
// `routes R delay D`, the output changes so far (std.audio.14) and the output's
// own delay in frames (std.audio.41). Input (std.audio.15) is in Input.swift, and the
// question whether the app may record (std.audio.15) in Access.swift. Input runs in a process of its
// own (Mic.swift); the requests are read in Serve.swift.

import AVFoundation
import Foundation

setvbuf(stdout, nil, _IOLBF, 0)

func reply(_ s: String) { print(s) }

/// `data` as a buffer: interleaved 16-bit PCM, or 32-bit floats when `f32`.
func makeBuffer(fmt: AVAudioFormat, ch: Int, data: Data, f32: Bool = false) -> AVAudioPCMBuffer? {
    let frames = data.count / ((f32 ? 4 : 2) * ch)
    guard frames > 0, let buf = AVAudioPCMBuffer(pcmFormat: fmt, frameCapacity: AVAudioFrameCount(frames)) else { return nil }
    buf.frameLength = AVAudioFrameCount(frames)
    data.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
        if f32 {
            for c in 0..<ch {
                let dst = buf.floatChannelData![c]
                for i in 0..<frames {
                    let bits = raw.loadUnaligned(fromByteOffset: (i * ch + c) * 4, as: UInt32.self)
                    dst[i] = Float(bitPattern: UInt32(littleEndian: bits))
                }
            }
        } else {
            let s = raw.bindMemory(to: Int16.self)
            for c in 0..<ch {
                let dst = buf.floatChannelData![c]
                for i in 0..<frames { dst[i] = Float(Int16(littleEndian: s[i * ch + c])) / 32768.0 }
            }
        }
    }
    return buf
}

func play(rate: Double, ch: Int, data: Data) {
    guard let fmt = AVAudioFormat(commonFormat: .pcmFormatFloat32, sampleRate: rate, channels: AVAudioChannelCount(ch), interleaved: false) else {
        return reply("error bad format")
    }
    guard let buf = makeBuffer(fmt: fmt, ch: ch, data: data) else { return reply("done") }
    let engine = AVAudioEngine()
    let node = AVAudioPlayerNode()
    engine.attach(node)
    engine.connect(node, to: engine.mainMixerNode, format: fmt)
    do { try engine.start() } catch { return reply("error \(error.localizedDescription)") }
    let done = DispatchSemaphore(value: 0)
    node.scheduleBuffer(buf, at: nil, options: [], completionCallbackType: .dataPlayedBack) { _ in done.signal() }
    node.play()
    done.wait()
    node.stop()
    engine.stop()
    reply("done")
}

func record(ms: Int, rate: Double, ch: Int) {
    if !nullMode {
        if let no = Lid.refusal() ?? inputRefusal() { return reply(no) }
        reply(Mic.allowed)
    }
    let engine = AVAudioEngine()
    let input = engine.inputNode
    let fmt = input.outputFormat(forBus: 0)
    guard fmt.sampleRate > 0, fmt.channelCount > 0 else { return reply("error no input device") }
    let n = Int(fmt.channelCount)
    var pcm = Data()
    let lock = NSLock()
    input.installTap(onBus: 0, bufferSize: 1024, format: fmt) { buf, _ in
        guard let cd = buf.floatChannelData else { return }
        var chunk = Data()
        for i in 0..<Int(buf.frameLength) {
            for c in 0..<n {
                let v = Int16(max(-1, min(1, cd[c][i])) * 32767).littleEndian
                withUnsafeBytes(of: v) { chunk.append(contentsOf: $0) }
            }
        }
        lock.lock(); pcm.append(chunk); lock.unlock()
    }
    do { try engine.start() } catch { return reply("error \(error.localizedDescription)") }
    Thread.sleep(forTimeInterval: Double(ms) / 1000.0)
    input.removeTap(onBus: 0)
    engine.stop()
    lock.lock(); let out = pcm; lock.unlock()
    reply("data \(Int(fmt.sampleRate)) \(n) \(out.base64EncodedString())")
}


/// With AIL_AUDIO_FAKE=1 the output is a pretend device (the silent clock) that the
/// requests `unplug` and `plug` take away and bring back, for a test (std.audio.14).
let fakeMode: Bool = !nullMode && ProcessInfo.processInfo.environment["AIL_AUDIO_FAKE"] == "1"
var fakePlugged = true

/// A running output stream (spec std.audio.12): chunks queue on one player node;
/// `played` counts frames that have been heard, `scheduled` frames queued.
/// With `--null` (or AIL_AUDIO_NULL=1) there is no device: the clock runs in real
/// time, so a test needs no sound hardware.
let nullMode: Bool = {
    if CommandLine.arguments.contains("--null") { return true }
    if let v = ProcessInfo.processInfo.environment["AIL_AUDIO_NULL"], !v.isEmpty, v != "0" { return true }
    return false
}()

final class OutStream {
    let engine = AVAudioEngine()
    let node = AVAudioPlayerNode()
    let fmt: AVAudioFormat
    let ch: Int
    let lock = NSLock()
    /// Held while the engine is started again: the notification and a write both do it.
    let starting = NSLock()
    var scheduled = 0
    var played = 0
    var generation = 0
    let silent = nullMode || fakeMode
    /// The pretend device went away and none has come yet.
    var lost = false
    let rate: Double
    var paused = false
    var nplayed = 0.0
    var last = Date()
    /// Output changes so far (std.audio.14).
    var routes = 0
    var observer: NSObjectProtocol?

    init?(rate: Double, ch: Int) {
        guard let f = AVAudioFormat(commonFormat: .pcmFormatFloat32, sampleRate: rate, channels: AVAudioChannelCount(ch), interleaved: false) else { return nil }
        fmt = f
        self.ch = ch
        self.rate = rate
        if silent { return }
        engine.attach(node)
        engine.connect(node, to: engine.mainMixerNode, format: f)
        do { try engine.start() } catch { return nil }
        node.play()
        // Headphones in or out, Bluetooth connected, the sample rate changed: the
        // engine stops itself and drops what was queued. Carry on, on the new
        // output, and count it, so the program can write again from where it is.
        observer = NotificationCenter.default.addObserver(
            forName: .AVAudioEngineConfigurationChange, object: engine, queue: nil
        ) { [weak self] _ in self?.outputChanged() }
    }

    func outputChanged() {
        node.stop()
        lock.lock(); generation += 1; scheduled = 0; played = 0; routes += 1; let wasPaused = paused; lock.unlock()
        restart(paused: wasPaused)
    }

    /// Starts the engine on the present output; false when there is none. A node on
    /// an engine that isn't running must not be told to play: that ends the process.
    @discardableResult
    func restart(paused wasPaused: Bool) -> Bool {
        starting.lock(); defer { starting.unlock() }
        engine.connect(node, to: engine.mainMixerNode, format: fmt)
        try? engine.start()
        guard engine.isRunning else { return false }
        if !wasPaused { node.play() }
        return true
    }

    /// False when there is no output device to take it (std.audio.14).
    func write(_ data: Data, f32: Bool = false) -> Bool {
        if fakeMode && !fakePlugged { return false }
        if !silent && !engine.isRunning && !restart(paused: paused) { return false }
        guard let buf = makeBuffer(fmt: fmt, ch: ch, data: data, f32: f32) else { return true }
        let frames = Int(buf.frameLength)
        lock.lock(); scheduled += frames; let gen = generation; lock.unlock()
        if silent { return true }
        node.scheduleBuffer(buf, at: nil, options: [], completionCallbackType: .dataPlayedBack) { [self] _ in
            lock.lock()
            if gen == generation { played += frames }
            lock.unlock()
        }
        return true
    }

    /// The pretend device's `unplug` and `plug`.
    func pretend(_ plugged: Bool) {
        lock.lock(); defer { lock.unlock() }
        if !plugged {
            generation += 1; scheduled = 0; played = 0; nplayed = 0; lost = true
        } else if lost {
            lost = false; routes += 1
        }
    }

    /// Drops everything queued and zeroes the clock (for a seek).
    func flush() {
        if !silent { node.stop() }
        lock.lock(); generation += 1; scheduled = 0; played = 0; nplayed = 0; lock.unlock()
        if !silent && !paused && engine.isRunning { node.play() }
    }

    /// Advances the silent clock to now. Caller holds `lock`.
    func tick() {
        let now = Date()
        if !paused { nplayed += now.timeIntervalSince(last) * rate }
        last = now
        nplayed = min(nplayed, Double(scheduled))
    }

    func pause() { lock.lock(); if silent { tick() }; paused = true; lock.unlock(); if !silent { node.pause() } }
    func resume() { lock.lock(); if silent { tick() }; paused = false; lock.unlock(); if !silent && engine.isRunning { node.play() } }

    /// The frames between the engine taking a frame and it being heard (std.audio.41):
    /// the device's own delay, or the whole path below the player where that is longer.
    /// `.dataPlayedBack` already waits for it, so `played` is what has been heard.
    /// Called without `lock`: the engine calls `outputChanged`, which takes it.
    func delay() -> Int {
        if silent { return 0 }
        let s = max(node.outputPresentationLatency, engine.outputNode.presentationLatency)
        return s.isFinite && s > 0 ? Int((s * rate).rounded()) : 0
    }

    func status() -> String {
        let late = delay()
        lock.lock(); defer { lock.unlock() }
        if silent {
            tick()
            played = Int(nplayed)
        }
        return "played \(played) buffered \(scheduled - played) routes \(routes) delay \(late)"
    }

    func close() {
        if let observer { NotificationCenter.default.removeObserver(observer) }
        if !silent { node.stop(); engine.stop() }
    }
}

signal(SIGPIPE, SIG_IGN)
if CommandLine.arguments.contains("--about") {
    InStream.about()
    reply("about lid: \(Lid.isClosed() ? "closed" : "open, or none"); the MacBook's own microphone: \(Lid.ownIsChosen() ? "yes" : "no")")
    exit(0)
}
if Mic.isInput { Mic.watchHost() }
reply("ready")
// The requests are served on a thread of their own, and this one runs the main run loop: the system's audio code may
// wait for something it has put there.
Thread.detachNewThread {
    Server.run()
    exit(0)
}
// A run loop with nothing in it returns at once.
_ = Timer.scheduledTimer(withTimeInterval: 3600, repeats: true) { _ in }
RunLoop.main.run()
