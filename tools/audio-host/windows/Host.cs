// The std.audio host for Windows (spec std.audio.9-10, ADR 0949): plays and
// records through WASAPI in shared mode. One text line in, one line out:
// `play RATE CH BASE64` -> `done`, `rec MS RATE CH` -> `data RATE CH BASE64`,
// the same protocol as the macOS host. Streaming output (std.audio.12):
// `open_stream RATE CH` -> `ok`, `write BASE64`, `clock`, `pause`, `resume`,
// `flush` -> `played N buffered M`, `close_stream` -> `ok`; `--null` (or
// $AIL_AUDIO_NULL=1) streams to a silent device with a real-time clock, so a
// test needs no sound card. Audio is little-endian 16-bit PCM,
// interleaved. The stream is opened as 16-bit PCM with the engine's
// converter (AUTOCONVERTPCM) so the clip's own rate and channel count work
// on any device. `writef BASE64` queues 32-bit floats (std.audio.13; the
// stream is 16-bit, so they are rounded to it). The status ends `routes R delay D`,
// the output changes so far (std.audio.14) and the output's own delay in frames
// (std.audio.41): when the default output changes
// the stream moves to the new one and drops what was queued. Streaming input
// (std.audio.15): `open_input RATE CH` -> `input RATE CH 0 ` (no name here),
// `read` -> `dataf RATE CH [BASE64]` (32-bit floats), `close_input` -> `ok`.
// C# 5 only: the .NET Framework's csc.exe builds it.
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

static class Com
{
    public static readonly Guid CLSID_Enumerator = new Guid("BCDE0395-E52F-467C-8E3D-C4579291692E");
    public static Guid IID_AudioClient = new Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2");
    public static Guid IID_RenderClient = new Guid("F294ACFC-3146-4483-A7BF-ADDCA7C260E2");
    public static Guid IID_CaptureClient = new Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317");
    public const uint CLSCTX_ALL = 23;
    public const int EDataFlowRender = 0, EDataFlowCapture = 1, ERoleConsole = 0;
    public const uint FLAGS_CONVERT = 0x80000000 | 0x08000000; // AUTOCONVERTPCM | SRC_DEFAULT_QUALITY
}

[ComImport, Guid("BCDE0395-E52F-467C-8E3D-C4579291692E")]
class MMDeviceEnumeratorObject { }

[ComImport, Guid("A95664D2-9614-4F35-A746-DE8DB63617E6"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDeviceEnumerator
{
    [PreserveSig] int EnumAudioEndpoints(int dataFlow, uint stateMask, out IntPtr devices);
    [PreserveSig] int GetDefaultAudioEndpoint(int dataFlow, int role, out IMMDevice device);
}

[ComImport, Guid("D666063F-1587-4E43-81F1-B948E807363F"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IMMDevice
{
    [PreserveSig] int Activate(ref Guid iid, uint clsCtx, IntPtr activationParams, [MarshalAs(UnmanagedType.IUnknown)] out object iface);
}

[ComImport, Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioClient
{
    [PreserveSig] int Initialize(int shareMode, uint streamFlags, long bufferDuration, long periodicity, IntPtr format, IntPtr sessionGuid);
    [PreserveSig] int GetBufferSize(out uint frames);
    [PreserveSig] int GetStreamLatency(out long latency);
    [PreserveSig] int GetCurrentPadding(out uint frames);
    [PreserveSig] int IsFormatSupported(int shareMode, IntPtr format, out IntPtr closest);
    [PreserveSig] int GetMixFormat(out IntPtr format);
    [PreserveSig] int GetDevicePeriod(out long defaultPeriod, out long minimumPeriod);
    [PreserveSig] int Start();
    [PreserveSig] int Stop();
    [PreserveSig] int Reset();
    [PreserveSig] int SetEventHandle(IntPtr eventHandle);
    [PreserveSig] int GetService(ref Guid iid, [MarshalAs(UnmanagedType.IUnknown)] out object service);
}

[ComImport, Guid("F294ACFC-3146-4483-A7BF-ADDCA7C260E2"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioRenderClient
{
    [PreserveSig] int GetBuffer(uint frames, out IntPtr data);
    [PreserveSig] int ReleaseBuffer(uint frames, uint flags);
}

[ComImport, Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAudioCaptureClient
{
    [PreserveSig] int GetBuffer(out IntPtr data, out uint frames, out uint flags, out ulong devicePosition, out ulong qpcPosition);
    [PreserveSig] int ReleaseBuffer(uint frames);
    [PreserveSig] int GetNextPacketSize(out uint frames);
}

class HostError : Exception
{
    public int Hr;
    public HostError(string m, int hr) : base(m) { Hr = hr; }
    public HostError(string m) : base(m) { }
    // AUDCLNT_E_DEVICE_INVALIDATED: the endpoint went away (headphones out, a new default).
    public bool Invalidated { get { return Hr == unchecked((int)0x88890004); } }
}

// A running output stream (spec std.audio.12): a writer thread feeds the
// WASAPI buffer from a queue; the engine has taken the frames written minus
// the frames still in its buffer, and `played` is what has been heard of
// them: all but the stream's latency (std.audio.41). With `--null` no device is opened
// and the clock runs in real time.
static class Out
{
    class Chunk { public byte[] Data; public int Off; }

    static readonly object mu = new object();
    static IAudioClient ac;
    static IAudioRenderClient rc;
    static uint size;
    static int block, rate;
    static bool isNull, paused, quit, started, open;
    static Queue<Chunk> q = new Queue<Chunk>();
    static long total, written;
    static double nplayed;
    static DateTime last;
    static Thread th;
    // The output is away (std.audio.14): writes answer `no device` until one comes.
    static bool gone;
    // With AIL_AUDIO_FAKE=1 the device is a pretend one that the requests `unplug`
    // and `plug` take away and bring back, so a test needs no sound card.
    public static bool Fake;
    static bool Plugged = true;
    static int routes, channels;
    // Frames of latency after the engine takes one, the frames it had taken at
    // `tookAt`, and the most that has been heard.
    static long delay, took, heard;
    static DateTime tookAt;

    public static bool Open { get { return open; } }

    public static void Start(int r, int ch, bool silent)
    {
        Close();
        lock (mu)
        {
            isNull = silent; rate = r; block = ch * 2; channels = ch; routes = 0;
            paused = quit = started = gone = false;
            Zero(); nplayed = 0; delay = 0;
            last = DateTime.UtcNow;
        }
        if (!silent)
        {
            Connect();
            th = new Thread(Writer);
            th.IsBackground = true;
            th.Start();
        }
        open = true;
    }

    // An empty queue and a clock at zero. Caller holds mu.
    static void Zero()
    {
        q.Clear(); total = written = took = heard = 0;
        tookAt = DateTime.UtcNow;
    }

    // The default output's client and render service. Caller holds mu or no thread runs.
    static void Connect()
    {
        if (Fake)
        {
            if (!Plugged) throw new HostError("no device");
            size = (uint)rate; delay = 0;
            return;
        }
        ac = Host.OpenClient(Com.EDataFlowRender, rate, channels);
        object o;
        Host.Check(ac.GetService(ref Com.IID_RenderClient, out o), "render service");
        rc = (IAudioRenderClient)o;
        Host.Check(ac.GetBufferSize(out size), "buffer size");
        long hns; // units of 100 ns
        delay = ac.GetStreamLatency(out hns) >= 0 && hns > 0 ? hns * rate / 10000000L : 0;
    }

    // The frames the device still holds. Caller holds mu.
    static uint Padding()
    {
        if (Fake)
        {
            if (!Plugged) throw new HostError("no device");
            return 0;
        }
        uint pad;
        Host.Check(ac.GetCurrentPadding(out pad), "padding");
        return pad;
    }

    static void Halt()
    {
        if (ac != null) { try { ac.Stop(); } catch (COMException) { } }
    }

    static void Drop()
    {
        Halt();
        if (ac != null) { Marshal.ReleaseComObject(ac); ac = null; rc = null; }
    }

    // The frames heard so far, of the `taken` the engine has: the last `delay` are on
    // their way, and arrive as time passes when it takes no more. Caller holds mu.
    static long Heard(long taken)
    {
        DateTime now = DateTime.UtcNow;
        if (taken != took) { took = taken; tookAt = now; }
        long due = delay - (long)((now - tookAt).TotalSeconds * rate);
        heard = Math.Max(heard, taken - Math.Max(0L, due));
        return heard;
    }

    // The output went away (std.audio.14): drop what was queued and zero the clock,
    // as a flush does, and move to the new default output if there is one. Caller holds mu.
    static void Lose()
    {
        Drop();
        Zero(); started = false; gone = true;
        Back();
    }

    // The pretend device's `unplug` and `plug`.
    public static void Pretend(bool plugged)
    {
        lock (mu) { Plugged = plugged; if (!plugged && open && !gone) Lose(); }
    }

    static void Back()
    {
        if (!gone) return;
        try { Connect(); gone = false; routes++; }
        catch (HostError) { Drop(); }
        catch (COMException) { Drop(); }
    }

    static void Writer()
    {
        lock (mu)
        {
            while (!quit)
            {
                try
                {
                    if (gone) { Monitor.Wait(mu, 200); Back(); continue; }
                    if (q.Count == 0 || paused) { Monitor.Wait(mu, 50); continue; }
                    int room = (int)(size - Padding());
                    if (room <= 0) { Monitor.Wait(mu, 5); continue; }
                    Chunk c = q.Peek();
                    int n = Math.Min(room, (c.Data.Length - c.Off) / block);
                    if (!Fake)
                    {
                        IntPtr dst;
                        Host.Check(rc.GetBuffer((uint)n, out dst), "get buffer");
                        Marshal.Copy(c.Data, c.Off, dst, n * block);
                        Host.Check(rc.ReleaseBuffer((uint)n, 0), "release buffer");
                    }
                    c.Off += n * block;
                    written += n;
                    if (c.Off >= c.Data.Length) q.Dequeue();
                    if (!started) { if (!Fake) Host.Check(ac.Start(), "start"); started = true; }
                }
                // Any failure of the device: it is opened anew, and the host goes on.
                catch (HostError) { Lose(); }
                catch (COMException) { Lose(); }
            }
        }
    }

    // Advances the silent clock to now. Caller holds mu.
    static void Tick()
    {
        DateTime now = DateTime.UtcNow;
        if (!paused) nplayed += (now - last).TotalSeconds * rate;
        last = now;
        if (nplayed > total) nplayed = total;
    }

    public static string Status()
    {
        lock (mu)
        {
            Back();
            long played;
            if (isNull)
            {
                Tick();
                played = (long)nplayed;
            }
            else if (gone) played = 0;
            else
            {
                long pad = 0;
                try { pad = Padding(); }
                catch (HostError) { Lose(); }
                played = written - pad;
                if (played < 0) played = 0;
                if (played > written) played = written;
                played = Heard(played);
            }
            return "played " + played + " buffered " + (total - played) + " routes " + routes + " delay " + delay;
        }
    }

    public static void Write(byte[] data)
    {
        lock (mu)
        {
            // A device that vanished since the last look is found here, not by the next request.
            if (!isNull && !gone)
            {
                try { Padding(); }
                catch (HostError) { Lose(); }
            }
            Back();
            if (gone) throw new HostError("no device");
            int frames = data.Length / block;
            if (frames > 0)
            {
                byte[] d = new byte[frames * block];
                Array.Copy(data, d, d.Length);
                Chunk c = new Chunk(); c.Data = d;
                q.Enqueue(c);
                total += frames;
                Monitor.PulseAll(mu);
            }
        }
    }

    // `writef` (std.audio.13): 32-bit floats, rounded and clamped to the 16-bit stream.
    public static void WriteF32(byte[] data)
    {
        int n = data.Length / 4;
        byte[] s16 = new byte[n * 2];
        for (int i = 0; i < n; i++)
        {
            float v = BitConverter.ToSingle(data, i * 4);
            if (float.IsNaN(v)) v = 0;
            if (v > 1) v = 1;
            if (v < -1) v = -1;
            short q = (short)Math.Round(v * 32767.0f);
            s16[i * 2] = (byte)q;
            s16[i * 2 + 1] = (byte)(q >> 8);
        }
        Write(s16);
    }

    public static void Pause()
    {
        lock (mu)
        {
            if (paused) return;
            if (isNull) Tick();
            if (!isNull && started) Halt();
            paused = true;
        }
    }

    public static void Resume()
    {
        lock (mu)
        {
            if (!paused) return;
            if (isNull) Tick();
            if (!isNull && started && ac != null) ac.Start();
            paused = false;
            Monitor.PulseAll(mu);
        }
    }

    public static void Flush()
    {
        lock (mu)
        {
            Zero(); nplayed = 0;
            if (!isNull && started) { if (ac != null) { ac.Stop(); ac.Reset(); } started = false; }
        }
    }

    public static void Close()
    {
        if (!open) return;
        lock (mu) { quit = true; Monitor.PulseAll(mu); }
        if (th != null) { th.Join(); th = null; }
        Drop();
        lock (mu) { q.Clear(); }
        open = false;
    }
}

// Streaming input (spec std.audio.15): a reader thread takes 32-bit float
// packets from WASAPI's capture client (the engine converts to the asked rate
// and channels) into a buffer that `Read` empties. At most a minute is kept.
// With `--null` no device is opened and `Read` gives silence in real time.
static class In
{
    static readonly object mu = new object();
    static IAudioClient ac;
    static IAudioCaptureClient cc;
    static bool isNull, quit, open;
    static int rate, ch;
    static MemoryStream buf = new MemoryStream();
    static DateTime last;
    static Thread th;
    static string failure;

    public static bool Open { get { return open; } }

    public static string Start(int r, int c, bool silent)
    {
        Close();
        lock (mu) { isNull = silent; rate = r; ch = c; quit = false; failure = null; buf.SetLength(0); last = DateTime.UtcNow; }
        if (!silent)
        {
            ac = Host.OpenClient(Com.EDataFlowCapture, r, c, true);
            object o;
            Host.Check(ac.GetService(ref Com.IID_CaptureClient, out o), "capture service");
            cc = (IAudioCaptureClient)o;
            Host.Check(ac.Start(), "start");
            th = new Thread(Reader);
            th.IsBackground = true;
            th.Start();
        }
        open = true;
        return "input " + r + " " + c + " 0 " + (silent ? "silent" : "");
    }

    static void Reader()
    {
        int block = ch * 4;
        long cap = (long)rate * 60 * block;
        while (true)
        {
            lock (mu) { if (quit) return; }
            try
            {
                uint n;
                Host.Check(cc.GetNextPacketSize(out n), "packet size");
                if (n == 0) { Thread.Sleep(5); continue; }
                IntPtr src; uint frames, flags; ulong dpos, qpc;
                Host.Check(cc.GetBuffer(out src, out frames, out flags, out dpos, out qpc), "get buffer");
                byte[] chunk = new byte[frames * block];
                if ((flags & 2) == 0) Marshal.Copy(src, chunk, 0, chunk.Length); // 2 = silent
                Host.Check(cc.ReleaseBuffer(frames), "release buffer");
                lock (mu)
                {
                    if (buf.Length + chunk.Length > cap)
                    {
                        byte[] old = buf.ToArray();
                        long keep = Math.Max(0, cap - chunk.Length);
                        buf.SetLength(0);
                        buf.Write(old, (int)(old.Length - Math.Min(keep, old.Length)), (int)Math.Min(keep, old.Length));
                    }
                    buf.Write(chunk, 0, chunk.Length);
                }
            }
            catch (HostError e) { lock (mu) { failure = e.Message; } return; }
        }
    }

    public static string Read()
    {
        lock (mu)
        {
            if (failure != null) return "error " + failure;
            if (isNull)
            {
                DateTime now = DateTime.UtcNow;
                long n = Math.Min((long)((now - last).TotalSeconds * rate), (long)rate * 60);
                if (n > 0) { buf.SetLength(0); buf.Write(new byte[n * ch * 4], 0, (int)(n * ch * 4)); last = now; }
            }
            string head = "dataf " + rate + " " + ch;
            if (buf.Length == 0) return head;
            string b64 = Convert.ToBase64String(buf.ToArray());
            buf.SetLength(0);
            return head + " " + b64;
        }
    }

    public static void Close()
    {
        if (!open) return;
        lock (mu) { quit = true; }
        if (th != null) { th.Join(); th = null; }
        if (ac != null) { ac.Stop(); Marshal.ReleaseComObject(ac); ac = null; cc = null; }
        lock (mu) { buf.SetLength(0); }
        open = false;
    }
}

static class Host
{
    static TextWriter outp;

    static void Reply(string s) { outp.WriteLine(s); outp.Flush(); }

    // std.audio.15: with the microphone turned off for apps in Settings, Windows denies access to it (E_ACCESSDENIED).
    static void Allowed(int hr, string what, int flow)
    {
        if (hr == unchecked((int)0x80070005) && flow != Com.EDataFlowRender)
            throw new HostError("input not allowed: turn it on in Settings, Privacy & security, Microphone", hr);
        Check(hr, what);
    }

    public static void Check(int hr, string what)
    {
        if (hr < 0)
            throw new HostError(what + " failed (0x" + hr.ToString("X8") + ")" + (hr == unchecked((int)0x80070490) ? ": no device" : ""), hr);
    }

    // A WAVEFORMATEX for 16-bit PCM, or 32-bit float with `f32`, in unmanaged
    // memory (the caller frees it).
    static IntPtr Format(int rate, int ch, bool f32)
    {
        IntPtr p = Marshal.AllocHGlobal(18);
        int width = f32 ? 4 : 2;
        int block = ch * width;
        Marshal.WriteInt16(p, 0, (short)(f32 ? 3 : 1));  // WAVE_FORMAT_IEEE_FLOAT or WAVE_FORMAT_PCM
        Marshal.WriteInt16(p, 2, (short)ch);
        Marshal.WriteInt32(p, 4, rate);
        Marshal.WriteInt32(p, 8, rate * block);
        Marshal.WriteInt16(p, 12, (short)block);
        Marshal.WriteInt16(p, 14, (short)(width * 8));
        Marshal.WriteInt16(p, 16, 0);
        return p;
    }

    // The default endpoint's audio client, started in shared mode with a one-second buffer.
    public static IAudioClient OpenClient(int flow, int rate, int ch)
    {
        return OpenClient(flow, rate, ch, false);
    }

    public static IAudioClient OpenClient(int flow, int rate, int ch, bool f32)
    {
        IMMDeviceEnumerator en = (IMMDeviceEnumerator)new MMDeviceEnumeratorObject();
        IMMDevice dev;
        Check(en.GetDefaultAudioEndpoint(flow, Com.ERoleConsole, out dev), flow == Com.EDataFlowRender ? "no output device" : "no input device");
        object o;
        Allowed(dev.Activate(ref Com.IID_AudioClient, Com.CLSCTX_ALL, IntPtr.Zero, out o), "activate", flow);
        IAudioClient ac = (IAudioClient)o;
        IntPtr fmt = Format(rate, ch, f32);
        try { Allowed(ac.Initialize(0, Com.FLAGS_CONVERT, 10000000L, 0, fmt, IntPtr.Zero), "initialize", flow); }
        finally { Marshal.FreeHGlobal(fmt); }
        return ac;
    }

    static void Play(int rate, int ch, byte[] data)
    {
        int block = ch * 2;
        int total = data.Length / block;
        if (total == 0) { Reply("done"); return; }
        IAudioClient ac = OpenClient(Com.EDataFlowRender, rate, ch);
        object o;
        Check(ac.GetService(ref Com.IID_RenderClient, out o), "render service");
        IAudioRenderClient rc = (IAudioRenderClient)o;
        uint size;
        Check(ac.GetBufferSize(out size), "buffer size");
        int pos = 0;
        bool started = false;
        while (pos < total)
        {
            uint pad;
            Check(ac.GetCurrentPadding(out pad), "padding");
            int n = Math.Min((int)(size - pad), total - pos);
            if (n > 0)
            {
                IntPtr dst;
                Check(rc.GetBuffer((uint)n, out dst), "get buffer");
                Marshal.Copy(data, pos * block, dst, n * block);
                Check(rc.ReleaseBuffer((uint)n, 0), "release buffer");
                pos += n;
            }
            if (!started) { Check(ac.Start(), "start"); started = true; }
            if (pos < total) Thread.Sleep(5);
        }
        // Everything is queued: wait for the device to play it out.
        uint left;
        do
        {
            Thread.Sleep(5);
            Check(ac.GetCurrentPadding(out left), "padding");
        } while (left > 0);
        ac.Stop();
        Reply("done");
    }

    static void Record(int ms, int rate, int ch)
    {
        IAudioClient ac = OpenClient(Com.EDataFlowCapture, rate, ch);
        object o;
        Check(ac.GetService(ref Com.IID_CaptureClient, out o), "capture service");
        IAudioCaptureClient cc = (IAudioCaptureClient)o;
        int block = ch * 2;
        long want = (long)ms * rate / 1000;
        MemoryStream pcm = new MemoryStream();
        long got = 0;
        Check(ac.Start(), "start");
        DateTime end = DateTime.UtcNow.AddMilliseconds(ms + 2000);
        while (got < want && DateTime.UtcNow < end)
        {
            uint n;
            Check(cc.GetNextPacketSize(out n), "packet size");
            if (n == 0) { Thread.Sleep(5); continue; }
            IntPtr src; uint frames, flags; ulong dpos, qpc;
            Check(cc.GetBuffer(out src, out frames, out flags, out dpos, out qpc), "get buffer");
            int take = (int)Math.Min((long)frames, want - got);
            byte[] chunk = new byte[take * block];
            if ((flags & 2) == 0) Marshal.Copy(src, chunk, 0, chunk.Length); // 2 = silent
            pcm.Write(chunk, 0, chunk.Length);
            got += take;
            Check(cc.ReleaseBuffer(frames), "release buffer");
        }
        ac.Stop();
        Reply("data " + rate + " " + ch + " " + Convert.ToBase64String(pcm.ToArray()));
    }

    static int Int(string s, int d)
    {
        int v;
        return int.TryParse(s, out v) ? v : d;
    }

    static int Main(string[] args)
    {
        string nv = Environment.GetEnvironmentVariable("AIL_AUDIO_NULL");
        bool silent = !string.IsNullOrEmpty(nv) && nv != "0";
        foreach (string a in args) if (a == "--null") silent = true;
        Out.Fake = !silent && Environment.GetEnvironmentVariable("AIL_AUDIO_FAKE") == "1";
        outp = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false));
        // `true` drops a byte-order mark: a .NET parent whose console is UTF-8 writes one first (#3193).
        TextReader inp = new StreamReader(Console.OpenStandardInput(), Encoding.ASCII, true, 1 << 20);
        Reply("ready");
        string line;
        while ((line = inp.ReadLine()) != null)
        {
            string[] p = line.Split(new char[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
            try
            {
                if (p.Length >= 3 && p[0] == "play")
                {
                    byte[] data = p.Length > 3 ? Convert.FromBase64String(p[3]) : new byte[0];
                    Play(Int(p[1], 44100), Math.Max(1, Int(p[2], 1)), data);
                }
                else if (p.Length >= 4 && p[0] == "rec")
                    Record(Int(p[1], 0), Int(p[2], 44100), Math.Max(1, Int(p[3], 1)));
                else if (p.Length >= 3 && p[0] == "open_stream")
                {
                    Out.Start(Int(p[1], 44100), Math.Max(1, Int(p[2], 1)), silent);
                    Reply("ok");
                }
                else if (p.Length >= 1 && Out.Fake && (p[0] == "unplug" || p[0] == "plug")) { Out.Pretend(p[0] == "plug"); Reply("ok"); }
                else if (p.Length >= 1 && p[0] == "close_stream" && Out.Open) { Out.Close(); Reply("ok"); }
                else if (p.Length >= 1 && Out.Open && p[0] == "write")
                {
                    Out.Write(p.Length > 1 ? Convert.FromBase64String(p[1]) : new byte[0]);
                    Reply(Out.Status());
                }
                else if (p.Length >= 1 && Out.Open && p[0] == "writef")
                {
                    Out.WriteF32(p.Length > 1 ? Convert.FromBase64String(p[1]) : new byte[0]);
                    Reply(Out.Status());
                }
                else if (p.Length >= 3 && p[0] == "open_input")
                    Reply(In.Start(Int(p[1], 48000), Math.Max(1, Int(p[2], 1)), silent));
                else if (p.Length >= 1 && p[0] == "read" && In.Open) Reply(In.Read());
                else if (p.Length >= 1 && p[0] == "close_input" && In.Open) { In.Close(); Reply("ok"); }
                else if (p.Length >= 1 && (p[0] == "read" || p[0] == "close_input")) Reply("error no input open");
                else if (p.Length >= 1 && Out.Open && p[0] == "clock") Reply(Out.Status());
                else if (p.Length >= 1 && Out.Open && p[0] == "pause") { Out.Pause(); Reply(Out.Status()); }
                else if (p.Length >= 1 && Out.Open && p[0] == "resume") { Out.Resume(); Reply(Out.Status()); }
                else if (p.Length >= 1 && Out.Open && p[0] == "flush") { Out.Flush(); Reply(Out.Status()); }
                else if (p.Length >= 1 && (p[0] == "close_stream" || p[0] == "write" || p[0] == "writef" || p[0] == "clock" || p[0] == "pause" || p[0] == "resume" || p[0] == "flush"))
                    Reply("error no stream open");
                else
                    Reply("error unknown request");
            }
            catch (HostError e) { Reply("error " + e.Message); }
            catch (COMException e) { Reply("error " + e.Message.Replace('\n', ' ').Replace('\r', ' ')); }
            catch (FormatException) { Reply("error bad audio data"); }
        }
        Out.Close();
        In.Close();
        return 0;
    }
}
