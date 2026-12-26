// The macOS audio host's requests, one line each (spec std.audio.9-15), served in order.

import Foundation

enum Server {
    static var stream: OutStream? = nil
    static var input: InStream? = nil

    /// Serves requests until the program closes the host's standard input.
    static func run() {
        while let line = readLine() {
            let p = line.split(separator: " ", omittingEmptySubsequences: true).map(String.init)
            switch p.first ?? "" {
            case "play" where p.count >= 3:
                let data = p.count > 3 ? (Data(base64Encoded: p[3]) ?? Data()) : Data()
                play(rate: Double(p[1]) ?? 44100, ch: max(1, Int(p[2]) ?? 1), data: data)
            case "rec" where p.count >= 4 && Mic.elsewhere:
                reply(Mic.once.open(line, seconds: (Double(p[1]) ?? 0) / 1000))
                Mic.once.stop()
            case "open_input" where p.count >= 3 && Mic.elsewhere:
                reply(Mic.input.open(line, seconds: 0))
            case "read" where Mic.elsewhere, "close_input" where Mic.elsewhere:
                reply(Mic.input.ask(line))
                if p[0] == "close_input" { Mic.input.stop() }
            case "rec" where p.count >= 4:
                record(ms: Int(p[1]) ?? 0, rate: Double(p[2]) ?? 44100, ch: Int(p[3]) ?? 1)
            case "open_stream" where p.count >= 3:
                stream?.close()
                if fakeMode && !fakePlugged { stream = nil; reply("error no device"); break }
                stream = OutStream(rate: Double(p[1]) ?? 44100, ch: max(1, Int(p[2]) ?? 1))
                reply(stream == nil ? "error bad format" : "ok")
            case "write" where stream != nil:
                let took = p.count < 2 || stream!.write(Data(base64Encoded: p[1]) ?? Data())
                reply(took ? stream!.status() : "error no device")
            case "writef" where stream != nil:
                let took = p.count < 2 || stream!.write(Data(base64Encoded: p[1]) ?? Data(), f32: true)
                reply(took ? stream!.status() : "error no device")
            case "open_input" where p.count >= 3:
                input?.close()
                input = nil
                if !nullMode {
                    if let no = Lid.refusal() ?? inputRefusal() { reply(no); break }
                    reply(Mic.allowed)
                }
                input = InStream(rate: Double(p[1]) ?? 48000, ch: max(1, Int(p[2]) ?? 1))
                reply(input?.info() ?? "error no input device")
            case "read" where input != nil:
                reply(input!.read())
            case "close_input" where input != nil:
                input!.close()
                input = nil
                reply("ok")
            case "read", "close_input":
                reply("error no input open")
            case "clock" where stream != nil:
                reply(stream!.status())
            case "pause" where stream != nil:
                stream!.pause()
                reply(stream!.status())
            case "resume" where stream != nil:
                stream!.resume()
                reply(stream!.status())
            case "flush" where stream != nil:
                stream!.flush()
                reply(stream!.status())
            case "unplug" where fakeMode, "plug" where fakeMode:
                fakePlugged = p[0] == "plug"
                stream?.pretend(fakePlugged)
                reply("ok")
            case "close_stream" where stream != nil:
                stream!.close()
                stream = nil
                reply("ok")
            case "write", "writef", "clock", "pause", "resume", "flush", "close_stream":
                reply("error no stream open")
            default:
                reply("error unknown request")
            }
        }
        Mic.input.stop()
    }
}
