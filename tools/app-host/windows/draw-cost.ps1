# What it costs the host to put a 3-D view's copied picture on screen (std.gfx3d.36), by several ways,
# into pictures in memory: no window opens, so it needs no visible desktop.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\draw-cost.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$code = @'
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static unsafe class DrawCost
{
    [DllImport("gdi32.dll")] static extern IntPtr CreateCompatibleDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern IntPtr CreateDIBSection(IntPtr dc, int[] info, uint use, out IntPtr bits, IntPtr map, uint at);
    [DllImport("gdi32.dll")] static extern IntPtr SelectObject(IntPtr dc, IntPtr thing);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr thing);
    [DllImport("gdi32.dll")] static extern bool DeleteDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern int SetStretchBltMode(IntPtr dc, int mode);
    [DllImport("gdi32.dll")] static extern bool GdiFlush();
    [DllImport("gdi32.dll")] static extern int StretchDIBits(IntPtr dc, int x, int y, int cw, int ch, int sx, int sy, int w, int h, IntPtr bits, int[] info, uint use, uint rop);

    /// A top-down 32-bit BITMAPINFOHEADER; with `masks`, red in the low byte as the mapping has it.
    static int[] Header(int w, int h, bool masks)
    {
        var a = new int[13];
        a[0] = 40; a[1] = w; a[2] = -h; a[3] = 1 | (32 << 16);
        if (masks) { a[4] = 3; a[10] = 0x0000FF; a[11] = 0x00FF00; a[12] = 0xFF0000; }
        return a;
    }

    static double Least(Action draw)
    {
        double least = 1e9;
        var clock = new Stopwatch();
        for (int i = 0; i < 10; i++)
        {
            clock.Restart();
            draw();
            least = Math.Min(least, clock.Elapsed.TotalMilliseconds);
        }
        return least;
    }

    static void Swap(uint* from, uint* to, int n)
    {
        for (int i = 0; i < n; i++)
        {
            uint p = from[i];
            to[i] = 0xFF000000u | ((p & 0xFF) << 16) | (p & 0xFF00) | ((p >> 16) & 0xFF);
        }
    }

    /// Bilinear by hand in 8-bit steps, red and blue swapped on the way.
    static void Enlarge(uint* from, int w, int h, uint* to, int cw, int ch)
    {
        int step = (int)(((long)w << 16) / cw), down = (int)(((long)h << 16) / ch);
        for (int y = 0; y < ch; y++)
        {
            int v = Math.Max(y * down + down / 2 - 32768, 0), row = v >> 16;
            uint fy = (uint)(v >> 8) & 255;
            uint* a = from + row * w, b = from + Math.Min(row + 1, h - 1) * w;
            for (int x = 0; x < cw; x++)
            {
                int u = Math.Max(x * step + step / 2 - 32768, 0), col = u >> 16, next = Math.Min(col + 1, w - 1);
                uint fx = (uint)(u >> 8) & 255;
                uint p = a[col], q = a[next], r = b[col], s = b[next];
                uint e = (((p & 0xFF00FF) * (256 - fx) + (q & 0xFF00FF) * fx) >> 8) & 0xFF00FF;
                uint f = (((r & 0xFF00FF) * (256 - fx) + (s & 0xFF00FF) * fx) >> 8) & 0xFF00FF;
                uint rb = (((e * (256 - fy)) + (f * fy)) >> 8) & 0xFF00FF;
                e = (((p & 0xFF00) * (256 - fx) + (q & 0xFF00) * fx) >> 8) & 0xFF00;
                f = (((r & 0xFF00) * (256 - fx) + (s & 0xFF00) * fx) >> 8) & 0xFF00;
                uint g = ((e * (256 - fy) + f * fy) >> 8) & 0xFF00;
                to[y * cw + x] = 0xFF000000u | (rb << 16) | g | (rb >> 16);
            }
        }
    }

    public static string Run(int w, int h, int cw, int ch)
    {
        IntPtr source = Marshal.AllocHGlobal(w * h * 4), big = Marshal.AllocHGlobal(cw * ch * 4);
        uint* px = (uint*)source;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                px[y * w + x] = (uint)((x & 255) | ((y & 255) << 8) | (((x ^ y) & 255) << 16));
        string line = "";
        using (var from = new Bitmap(w, h, w * 4, PixelFormat.Format32bppRgb, source))
        using (var bgr = new Bitmap(w, h, PixelFormat.Format32bppPArgb))
        using (var to = new Bitmap(cw, ch, PixelFormat.Format32bppPArgb))
        using (var g = Graphics.FromImage(to))
        using (var matrix = new ImageAttributes())
        using (var plain = new ImageAttributes())
        {
            matrix.SetColorMatrix(new ColorMatrix(new float[][] {
                new float[] { 0, 0, 1, 0, 0 }, new float[] { 0, 1, 0, 0, 0 }, new float[] { 1, 0, 0, 0, 0 },
                new float[] { 0, 0, 0, 1, 0 }, new float[] { 0, 0, 0, 0, 1 } }));
            matrix.SetWrapMode(WrapMode.TileFlipXY);
            plain.SetWrapMode(WrapMode.TileFlipXY);
            g.PixelOffsetMode = PixelOffsetMode.Half;
            var all = new Rectangle(0, 0, cw, ch);
            Action swap = () =>
            {
                var d = bgr.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppPArgb);
                Swap((uint*)source, (uint*)d.Scan0, w * h);
                bgr.UnlockBits(d);
            };
            foreach (var how in new[] { InterpolationMode.NearestNeighbor, InterpolationMode.Bilinear })
            {
                g.InterpolationMode = how;
                string name = how == InterpolationMode.Bilinear ? "bilinear" : "nearest";
                line += string.Format(" | matrix {0} {1:N1}", name, Least(() =>
                {
                    g.DrawImage(from, all, 0, 0, w, h, GraphicsUnit.Pixel, matrix);
                    g.Flush(FlushIntention.Sync);
                }));
                line += string.Format(" | swapped {0} {1:N1}", name, Least(() =>
                {
                    swap();
                    g.DrawImage(bgr, all, 0, 0, w, h, GraphicsUnit.Pixel, plain);
                    g.Flush(FlushIntention.Sync);
                }));
            }
        }
        IntPtr dc = CreateCompatibleDC(IntPtr.Zero), bits;
        IntPtr dib = CreateDIBSection(dc, Header(cw, ch, false), 0, out bits, IntPtr.Zero, 0);
        IntPtr was = SelectObject(dc, dib);
        var info = Header(w, h, true);
        foreach (int mode in new[] { 3 /* COLORONCOLOR */, 4 /* HALFTONE */ })
        {
            SetStretchBltMode(dc, mode);
            int rows = 0;
            double ms = Least(() =>
            {
                rows = StretchDIBits(dc, 0, 0, cw, ch, 0, 0, w, h, source, info, 0, 0x00CC0020);
                GdiFlush();
            });
            line += string.Format(" | gdi {0} {1:N1}{2}", mode == 3 ? "nearest" : "halftone", ms, rows > 0 ? "" : " (failed)");
        }
        line += string.Format(" | own bilinear {0:N1}", Least(() => Enlarge((uint*)source, w, h, (uint*)big, cw, ch)));
        SelectObject(dc, was);
        DeleteObject(dib);
        DeleteDC(dc);
        Marshal.FreeHGlobal(source);
        Marshal.FreeHGlobal(big);
        return line;
    }
}
'@
$how = New-Object System.CodeDom.Compiler.CompilerParameters
$how.CompilerOptions = '/unsafe /optimize'
[void]$how.ReferencedAssemblies.Add('System.dll')
[void]$how.ReferencedAssemblies.Add('System.Drawing.dll')
Add-Type -TypeDefinition $code -CompilerParameters $how
foreach ($case in @(@(960, 540, 1920, 1080), @(1920, 1080, 2560, 1440), @(1280, 720, 3840, 2160), @(1920, 1080, 1920, 1080))) {
    $w, $h, $cw, $ch = $case
    Write-Output ("{0}x{1} into {2}x{3} (ms){4}" -f $w, $h, $cw, $ch, [DrawCost]::Run($w, $h, $cw, $ch))
}
