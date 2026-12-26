// Checks Surfaces.Draw (std.gfx.8, std.gfx3d.36) by drawing a mapped picture into a picture in memory:
// no window opens. draw-check.ps1 compiles this together with Host.cs.
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO.MemoryMappedFiles;

static class DrawCheck
{
    static int failed;

    static void Say(bool ok, string what)
    {
        if (!ok) failed++;
        Console.WriteLine((ok ? "ok   " : "FAIL ") + what);
    }

    /// Maps a w by h picture whose pixel x, y is red x, green y, blue 7 (as the mapping has it, R first),
    /// draws it as a cw by ch canvas and gives the canvas and the milliseconds of the best of 10 draws.
    static Bitmap Drawn(int w, int h, int cw, int ch, bool smooth, out double ms)
    {
        string name = "ail-draw-check-" + Process.GetCurrentProcess().Id + "-" + w + "x" + cw + smooth;
        var file = MemoryMappedFile.CreateNew(name, (long)w * h * 4);
        using (var view = file.CreateViewAccessor())
        {
            var row = new byte[w * 4];
            for (int y = 0; y < h; y++)
            {
                for (int x = 0; x < w; x++)
                {
                    row[x * 4] = (byte)x; row[x * 4 + 1] = (byte)y; row[x * 4 + 2] = 7; row[x * 4 + 3] = 255;
                }
                view.WriteArray((long)y * w * 4, row, 0, row.Length);
            }
        }
        string id = "c" + w + "x" + cw + smooth;
        bool mapped = Surfaces.Attach(Json.Parse("{\"id\":\"" + id + "\",\"w\":" + w + ",\"h\":" + h + ",\"stride\":" + (w * 4)
            + ",\"offset\":0,\"count\":1,\"name\":\"" + name + "\",\"smooth\":" + (smooth ? "true" : "false") + "}"));
        Say(mapped, "mapped " + w + "x" + h);
        var to = new Bitmap(cw, ch, PixelFormat.Format32bppPArgb);
        ms = 1e9;
        using (var g = Graphics.FromImage(to))
        {
            var clock = new Stopwatch();
            for (int i = 0; i < 10; i++)
            {
                clock.Restart();
                Surfaces.Draw(id, g, new Size(cw, ch));
                ms = Math.Min(ms, clock.Elapsed.TotalMilliseconds);
            }
        }
        Surfaces.Remove(id);
        file.Dispose();
        return to;
    }

    static bool Is(Bitmap b, int x, int y, int r, int g, int blue)
    {
        Color c = b.GetPixel(x, y);
        if (c.R == r && c.G == g && c.B == blue) return true;
        Console.WriteLine("     at " + x + "," + y + " got " + c.R + "," + c.G + "," + c.B + " want " + r + "," + g + "," + blue);
        return false;
    }

    static int Main()
    {
        double ms;
        using (var b = Drawn(64, 48, 64, 48, true, out ms))
            Say(Is(b, 0, 0, 0, 0, 7) && Is(b, 63, 47, 63, 47, 7) && Is(b, 10, 20, 10, 20, 7), "same size is exact, red and blue in place");
        using (var b = Drawn(64, 48, 128, 96, false, out ms))
            Say(Is(b, 20, 40, 10, 20, 7) && Is(b, 21, 41, 10, 20, 7), "2-D enlarged without smoothing");
        // Pixel 20 of 128 has its middle at source 10.25, so it mixes pixels 9 and 10 (middles 9.5, 10.5).
        using (var b = Drawn(64, 48, 128, 96, true, out ms))
            Say(Is(b, 20, 40, 9, 19, 7) && Is(b, 0, 0, 0, 0, 7) && Is(b, 127, 95, 63, 47, 7), "3-D enlarged smoothly");
        int[][] sizes = { new[] { 960, 540, 1920, 1080 }, new[] { 1920, 1080, 2560, 1440 }, new[] { 1280, 720, 3840, 2160 },
                          new[] { 1920, 1080, 1920, 1080 } };
        foreach (var s in sizes)
        {
            using (var b = Drawn(s[0], s[1], s[2], s[3], true, out ms))
                Console.WriteLine("{0}x{1} into {2}x{3}: {4:N1} ms", s[0], s[1], s[2], s[3], ms);
        }
        Console.WriteLine(failed == 0 ? "draw check: GREEN" : "draw check: RED");
        return failed == 0 ? 0 : 1;
    }
}
