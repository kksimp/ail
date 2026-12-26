# What the host pays to draw a 3-D view's copied picture (std.gfx3d.36), by GDI+, into a picture in
# memory: no window opens, so it needs no visible desktop.
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\app-host\windows\draw-cost.ps1
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$code = @'
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;

public static class DrawCost
{
    /// The least of 30 draws of a w by h picture over a cw by ch one, in milliseconds.
    public static double Run(int w, int h, int cw, int ch, InterpolationMode how)
    {
        using (var from = new Bitmap(w, h, PixelFormat.Format32bppRgb))
        using (var to = new Bitmap(cw, ch, PixelFormat.Format32bppPArgb))
        using (var g = Graphics.FromImage(to))
        using (var swap = new ImageAttributes())
        {
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++)
                    from.SetPixel(x, y, Color.FromArgb(255, x % 256, y % 256, (x ^ y) % 256));
            swap.SetColorMatrix(new ColorMatrix(new float[][] {
                new float[] { 0, 0, 1, 0, 0 }, new float[] { 0, 1, 0, 0, 0 }, new float[] { 1, 0, 0, 0, 0 },
                new float[] { 0, 0, 0, 1, 0 }, new float[] { 0, 0, 0, 0, 1 } }));
            swap.SetWrapMode(WrapMode.TileFlipXY);
            g.InterpolationMode = how;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            double least = 1e9;
            var clock = new Stopwatch();
            for (int i = 0; i < 30; i++)
            {
                clock.Restart();
                g.DrawImage(from, new Rectangle(0, 0, cw, ch), 0, 0, w, h, GraphicsUnit.Pixel, swap);
                g.Flush(FlushIntention.Sync);
                least = Math.Min(least, clock.Elapsed.TotalMilliseconds);
            }
            return least;
        }
    }
}
'@
Add-Type -TypeDefinition $code -ReferencedAssemblies System.Drawing
foreach ($case in @(@(960, 540, 1920, 1080), @(1920, 1080, 2560, 1440), @(1280, 720, 3840, 2160), @(1920, 1080, 1920, 1080))) {
    $w, $h, $cw, $ch = $case
    $near = [DrawCost]::Run($w, $h, $cw, $ch, [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor)
    $smooth = [DrawCost]::Run($w, $h, $cw, $ch, [System.Drawing.Drawing2D.InterpolationMode]::Bilinear)
    Write-Output ("{0}x{1} into {2}x{3}: nearest {4:N1} ms, bilinear {5:N1} ms" -f $w, $h, $cw, $ch, $near, $smooth)
}
