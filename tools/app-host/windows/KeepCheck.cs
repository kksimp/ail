// Is the 3-D picture still there after its view was resized? Sends a Windows host the lines a 3-D program sends and asks two
// things after each resize: the color in the middle of the host's own picture of its window (AIL_APP_SHOT), and whether the host
// answers `vsync`, which it does only for a canvas that has a 3-D picture. Before any resize each of the two must tell a canvas
// with a picture from an empty one, or it is not used. No AIL, no graphics card and no visible screen needed.
//   KeepCheck.exe HOST.exe plain|keep [ROUNDS]
//     plain = the lines of a program from before ADR 1902, keep = after it
// Prints `missing N of ROUNDS`. Exits 0 when nothing is missing, 1 when something is, 2 when the run says nothing.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

static class KeepCheck
{
    const int Guard = 16384;
    const int Back = 0x102030;
    static readonly List<IntPtr> held = new List<IntPtr>(); // a mapping lives as long as somebody holds it
    static readonly string run = Process.GetCurrentProcess().Id + "-" + Environment.TickCount;
    static string png;
    static StreamWriter to;
    static int made, views, vsyncs;

    /// Lets what was sent settle, then has the host draw its picture: the color in its middle, and if a `vsync` came with it.
    static int Look(out bool vsync)
    {
        Thread.Sleep(150);
        Thread.VolatileWrite(ref vsyncs, 0);
        Send(View());
        int c = Middle();
        Thread.Sleep(100);
        vsync = Thread.VolatileRead(ref vsyncs) > 0;
        return c;
    }

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
    static extern IntPtr CreateFileMappingA(IntPtr file, IntPtr rights, uint access, uint high, uint low, string name);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr MapViewOfFile(IntPtr map, uint access, uint high, uint low, UIntPtr bytes);
    [DllImport("kernel32.dll")] static extern bool UnmapViewOfFile(IntPtr view);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);

    /// Both buffers of a new w x h surface in one color, and its `surface` line.
    static string Surface(int w, int h, int rgb)
    {
        int stride = w * 4, body = stride * h * 2;
        string name = "Local\\ail-keep-" + run + "-" + made++;
        IntPtr file = CreateFileMappingA(new IntPtr(-1), IntPtr.Zero, 4 /* PAGE_READWRITE */, 0, (uint)(Guard + body + Guard), name);
        IntPtr at = file == IntPtr.Zero ? file : MapViewOfFile(file, 2 /* FILE_MAP_WRITE */, 0, 0, UIntPtr.Zero);
        if (at == IntPtr.Zero) throw new Exception("no file mapping: error " + Marshal.GetLastWin32Error());
        held.Add(file);
        var px = new byte[body];
        for (int i = 0; i < body; i += 4) { px[i] = (byte)(rgb >> 16); px[i + 1] = (byte)(rgb >> 8); px[i + 2] = (byte)rgb; px[i + 3] = 255; }
        Marshal.Copy(px, 0, new IntPtr(at.ToInt64() + Guard), body);
        UnmapViewOfFile(at);
        return "{\"v\":1,\"t\":\"surface\",\"id\":\"g\",\"w\":" + w + ",\"h\":" + h + ",\"stride\":" + stride + ",\"offset\":" + Guard
            + ",\"count\":2,\"name\":\"" + name.Replace("\\", "\\\\") + "\",\"fit\":false,\"focus\":false}\n";
    }

    /// A view line; the host writes its picture 400 ms after the last one.
    static string View()
    {
        return "{\"v\":1,\"t\":\"view\",\"title\":\"keep " + views++ + "\",\"focus\":\"\",\"background\":" + Back + ",\"size\":{\"w\":500,\"h\":340},"
            + "\"tree\":{\"kind\":\"Canvas\",\"id\":\"g\",\"w\":0,\"h\":0,\"ops\":[]}}\n";
    }

    /// Sends the lines at once, as a program does at the end of a turn.
    static void Send(string lines)
    {
        to.Write(lines);
        to.Flush();
    }

    /// The color in the middle of the next picture the host writes, or -1.
    static int Middle()
    {
        for (int i = 0; i < 300; i++)
        {
            Thread.Sleep(50);
            if (!File.Exists(png)) continue;
            try
            {
                int c;
                using (var bmp = new Bitmap(png)) c = bmp.GetPixel(bmp.Width / 2, bmp.Height / 2).ToArgb() & 0xffffff;
                File.Delete(png);
                return c;
            }
            catch (Exception) { } // still being written
        }
        return -1;
    }

    static bool Near(int a, int b)
    {
        return a >= 0 && Math.Abs((a >> 16) - (b >> 16)) < 9 && Math.Abs((a >> 8 & 255) - (b >> 8 & 255)) < 9 && Math.Abs((a & 255) - (b & 255)) < 9;
    }

    static int Main(string[] args)
    {
        string off = "{\"v\":1,\"t\":\"viewoff\",\"id\":\"g\",\"surfaces\":[]" + (args[1] == "keep" ? ",\"keep\":true" : "") + "}\n";
        const string present = "{\"v\":1,\"t\":\"present\",\"id\":\"g\",\"buf\":0}\n";
        int rounds = args.Length > 2 ? int.Parse(args[2]) : 60;
        png = Path.Combine(Path.GetTempPath(), "ail-keep-" + run + ".png");
        var psi = new ProcessStartInfo(Path.GetFullPath(args[0]));
        psi.UseShellExecute = false;
        psi.RedirectStandardInput = true;
        psi.RedirectStandardOutput = true;
        psi.EnvironmentVariables["AIL_APP_SHOT"] = png;
        Process p = Process.Start(psi);
        p.OutputDataReceived += delegate(object o, DataReceivedEventArgs e) { if (e.Data != null && e.Data.Contains("\"kind\":\"vsync\"")) Interlocked.Increment(ref vsyncs); };
        p.BeginOutputReadLine();
        to = new StreamWriter(p.StandardInput.BaseStream, new UTF8Encoding(false));
        int missing = 0, code = 2;
        try
        {
            bool v0, v1;
            Send(View());
            Middle();
            int empty = Look(out v0);
            Send(Surface(500, 340, 0x2080a0) + present);
            int shown = Look(out v1);
            bool byPicture = Near(empty, Back) && Near(shown, 0x2080a0), byVsync = !v0 && v1;
            Console.WriteLine("  told by: " + (byPicture ? "picture " : "") + (byVsync ? "vsync" : ""));
            if (!byPicture && !byVsync)
                Console.WriteLine("  NO ANSWER: before any resize the picture shows " + empty.ToString("x6") + " then " + shown.ToString("x6") + ", not 102030 then 2080a0, and vsync is " + v0 + " then " + v1);
            else
            {
                for (int r = 0; r < rounds; r++)
                {
                    // One resize, or five with a frame's time between them; every other pair also changes the window, which
                    // keeps the host's window thread busy. Each picture has a color of its own.
                    int want = 0, n = r % 2 == 0 ? 1 : 5;
                    bool busy = r % 4 > 1;
                    for (int k = 0; k < n; k++)
                    {
                        if (k > 0) Thread.Sleep(16);
                        want = 0x400000 | (r * 5 % 200 + 20) << 8 | k * 40 + 20;
                        Send((busy ? View() : "") + off + Surface(480 + r % 7 + k, 320 + r % 5 + k, want) + present);
                    }
                    bool vsync;
                    int got = Look(out vsync);
                    if (got < 0) { Console.WriteLine("  NO ANSWER: no picture from the host in round " + (r + 1)); return 2; }
                    if ((!byPicture || Near(got, want)) && (!byVsync || vsync)) continue;
                    missing++;
                    if (missing <= 3) Console.WriteLine("  round " + (r + 1) + ", " + n + " resize(s)" + (busy ? " and a changed window: " : ": ") + got.ToString("x6") + (Near(got, Back) ? " (the empty background)" : "") + ", sent " + want.ToString("x6") + (vsync ? ", vsync" : ", no vsync"));
                }
                Console.WriteLine("  missing " + missing + " of " + rounds);
                code = missing == 0 ? 0 : 1;
            }
        }
        catch (IOException) { Console.WriteLine("  NO ANSWER: the host ended by itself"); }
        finally
        {
            try { to.Close(); } catch (Exception) { }
            if (!p.WaitForExit(10000)) p.Kill();
            foreach (IntPtr h in held) CloseHandle(h);
            if (File.Exists(png)) File.Delete(png);
        }
        return code;
    }
}
