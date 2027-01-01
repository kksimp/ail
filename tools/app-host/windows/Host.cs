// The generic Win32 host for std.app (ADR 0838): draws whatever view tree the
// AIL program sends (WinForms controls plus one GDI+ canvas control) and
// reports what the user does, over the same NDJSON protocol as
// tools/app-host/macos (std.app.7-8, 13). It knows nothing about any one app.
// Written in C# 5 so the csc.exe that ships with Windows builds it.

using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.Net;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

// ---- JSON ----------------------------------------------------------------

/// std.app.49: ES_CONTINUOUS | ES_SYSTEM_REQUIRED while the app asks, ES_CONTINUOUS to let go.
static class Awake
{
    [DllImport("kernel32.dll")]
    static extern uint SetThreadExecutionState(uint flags);
    public static void Set(bool on) { SetThreadExecutionState(on ? 0x80000001u : 0x80000000u); }
}

static class Json
{
    public static object Parse(string s)
    {
        int i = 0;
        try { return Value(s, ref i); } catch (Exception) { return null; }
    }

    static void Ws(string s, ref int i) { while (i < s.Length && char.IsWhiteSpace(s[i])) i++; }

    static object Value(string s, ref int i)
    {
        Ws(s, ref i);
        char c = s[i];
        if (c == '{')
        {
            var d = new Dictionary<string, object>();
            i++; Ws(s, ref i);
            if (s[i] == '}') { i++; return d; }
            while (true)
            {
                Ws(s, ref i);
                string k = Str(s, ref i);
                Ws(s, ref i); i++; // ':'
                d[k] = Value(s, ref i);
                Ws(s, ref i);
                if (s[i++] == '}') return d;
            }
        }
        if (c == '[')
        {
            var l = new List<object>();
            i++; Ws(s, ref i);
            if (s[i] == ']') { i++; return l; }
            while (true)
            {
                l.Add(Value(s, ref i));
                Ws(s, ref i);
                if (s[i++] == ']') return l;
            }
        }
        if (c == '"') return Str(s, ref i);
        if (string.CompareOrdinal(s, i, "true", 0, 4) == 0) { i += 4; return true; }
        if (string.CompareOrdinal(s, i, "false", 0, 5) == 0) { i += 5; return false; }
        if (string.CompareOrdinal(s, i, "null", 0, 4) == 0) { i += 4; return null; }
        int st = i;
        while (i < s.Length && "+-0123456789.eE".IndexOf(s[i]) >= 0) i++;
        return double.Parse(s.Substring(st, i - st), CultureInfo.InvariantCulture);
    }

    static string Str(string s, ref int i)
    {
        var b = new StringBuilder();
        i++; // opening quote
        while (s[i] != '"')
        {
            char c = s[i++];
            if (c != '\\') { b.Append(c); continue; }
            c = s[i++];
            switch (c)
            {
                case 'n': b.Append('\n'); break;
                case 't': b.Append('\t'); break;
                case 'r': b.Append('\r'); break;
                case 'b': b.Append('\b'); break;
                case 'f': b.Append('\f'); break;
                case 'u': b.Append((char)Convert.ToInt32(s.Substring(i, 4), 16)); i += 4; break;
                default: b.Append(c); break;
            }
        }
        i++;
        return b.ToString();
    }

    public static string Quote(string s)
    {
        var b = new StringBuilder("\"");
        foreach (char c in s)
        {
            switch (c)
            {
                case '"': b.Append("\\\""); break;
                case '\\': b.Append("\\\\"); break;
                case '\n': b.Append("\\n"); break;
                case '\r': b.Append("\\r"); break;
                case '\t': b.Append("\\t"); break;
                default:
                    if (c < 0x20) b.Append("\\u").Append(((int)c).ToString("x4"));
                    else b.Append(c);
                    break;
            }
        }
        return b.Append('"').ToString();
    }

    public static string Text(object o) { return o as string ?? ""; }
    public static double Num(object o) { return o is double ? (double)o : 0; }
    public static bool Flag(object o) { return o is bool && (bool)o; }
    public static object Get(object d, string k)
    {
        var m = d as Dictionary<string, object>;
        object v;
        return m != null && m.TryGetValue(k, out v) ? v : null;
    }
}

// ---- Protocol ------------------------------------------------------------

/// std.app.31 (ADR 1017): the primary display's size in points and its scale.
static class ScreenInfo
{
    public static double W { get { return Screen.PrimaryScreen.Bounds.Width * 96.0 / Dpi; } }
    public static double H { get { return Screen.PrimaryScreen.Bounds.Height * 96.0 / Dpi; } }
    static double Dpi
    {
        get
        {
            using (Graphics g = Graphics.FromHwnd(IntPtr.Zero)) return g.DpiX;
        }
    }
}

/// Writes events to standard output, one JSON object per line (std.app.8).
static class Outbox
{
    static readonly object gate = new object();
    static Stream stdout = Console.OpenStandardOutput();
    static bool greeted;

    public static void Send(string kind, params object[] kv)
    {
        var b = new StringBuilder("{");
        var parts = new List<string>();
        parts.Add("\"kind\":" + Json.Quote(kind));
        for (int i = 0; i + 1 < kv.Length; i += 2)
        {
            object v = kv[i + 1];
            string t;
            if (v is string) t = Json.Quote((string)v);
            else if (v is bool) t = (bool)v ? "true" : "false";
            else t = Convert.ToDouble(v, CultureInfo.InvariantCulture).ToString("0.###", CultureInfo.InvariantCulture);
            parts.Add(Json.Quote((string)kv[i]) + ":" + t);
        }
        lock (gate)
        {
            if (!greeted) { parts.Add("\"v\":1"); greeted = true; }
            b.Append(string.Join(",", parts.ToArray())).Append("}\n");
            byte[] data = new UTF8Encoding(false).GetBytes(b.ToString());
            try { stdout.Write(data, 0, data.Length); stdout.Flush(); } catch (IOException) { }
        }
    }
}

// ---- View tree -----------------------------------------------------------

abstract class Op { }
class StrOp : Op { public double X, Y, Size; public string Text, Font; public int Fg; public bool Bold, Italic, Underline; public double Spacing; }
class FillOp : Op { public double X, Y, W, H; public int Color; }
class ShadeOp : Op { public double X, Y, W, H, Alpha; public int Color; }
class StrokeOp : Op { public double X1, Y1, X2, Y2, Width; public int Color; }
class RoundOp : Op { public double X, Y, W, H, R, Alpha, Stroke; public int Color; }
class PolyOp : Op { public float[] Points; public double Alpha; public int Color; }
class LineOp : Op { public float[] Points; public double Width; public int Color; }
class PicOp : Op { public double X, Y, W, H; public string Src; }
class BitmapOp : Op { public double X, Y, W, H; public string Id; }
class ClipOp : Op { public double X, Y, W, H; public double[] Radii; } // Radii: tl, tr, br, bl (std.app.37), or null
class UnclipOp : Op { }
class CursorOp : Op { public double X, Y, W, H; public string Shape; } // std.app.41
class TipOp : Op { public double X, Y, W, H; public string Text; } // std.app.42
class CaretOp : Op { public double X, Y, H; } // std.app.44

class Node
{
    public string Kind = "", Id = "", Text = "", Hint = "";
    public bool On;
    public double W, H;
    public List<Node> Kids = new List<Node>();
    public List<Op> Ops = new List<Op>();

    /// The tree's shape, ignoring what changes without a rebuild.
    public string Shape()
    {
        var b = new StringBuilder();
        Shape(b);
        return b.ToString();
    }

    void Shape(StringBuilder b)
    {
        b.Append('(').Append(Kind).Append(' ').Append(Id);
        if (Kind == "Button" || Kind == "Toggle") b.Append(' ').Append(Text);
        if (Kind == "Field") b.Append(' ').Append(Hint);
        if (Kind == "Canvas") b.Append(' ').Append(W).Append('x').Append(H);
        foreach (Node k in Kids) k.Shape(b);
        b.Append(')');
    }

    public static Node Decode(object any)
    {
        var n = new Node();
        n.Kind = Json.Text(Json.Get(any, "kind"));
        n.Id = Json.Text(Json.Get(any, "id"));
        switch (n.Kind)
        {
            case "Label": n.Text = Json.Text(Json.Get(any, "text")); break;
            case "Button": case "Toggle": n.Text = Json.Text(Json.Get(any, "caption")); n.On = Json.Flag(Json.Get(any, "on")); break;
            case "Field": n.Text = Json.Text(Json.Get(any, "value")); n.Hint = Json.Text(Json.Get(any, "hint")); break;
            case "Column": case "Row":
                var kids = Json.Get(any, "kids") as List<object>;
                if (kids != null) foreach (object k in kids) n.Kids.Add(Decode(k));
                break;
            case "Spacer": break;
            case "Canvas":
                n.W = Json.Num(Json.Get(any, "w")); n.H = Json.Num(Json.Get(any, "h"));
                var ops = Json.Get(any, "ops") as List<object>;
                if (ops != null) foreach (object o in ops) { Op op = DecodeOp(o); if (op != null) n.Ops.Add(op); }
                break;
            default: n.Kind = "Label"; n.Text = "unknown node"; break;
        }
        return n;
    }

    // The `points` array of a Poly or Line (std.app.32).
    static float[] Pts(object d)
    {
        var l = Json.Get(d, "points") as List<object>;
        if (l == null) return new float[0];
        var a = new float[l.Count];
        for (int i = 0; i < a.Length; i++) a[i] = (float)Json.Num(l[i]);
        return a;
    }

    static Op DecodeOp(object d)
    {
        double X = Json.Num(Json.Get(d, "x")), Y = Json.Num(Json.Get(d, "y")), W = Json.Num(Json.Get(d, "w")), H = Json.Num(Json.Get(d, "h"));
        int color = (int)Json.Num(Json.Get(d, "color"));
        switch (Json.Text(Json.Get(d, "kind")))
        {
            case "Str":
                return new StrOp { X = X, Y = Y, Text = Json.Text(Json.Get(d, "text")), Font = Json.Text(Json.Get(d, "font")),
                    Size = Json.Num(Json.Get(d, "size")), Fg = (int)Json.Num(Json.Get(d, "fg")), Bold = Json.Flag(Json.Get(d, "bold")),
                    Italic = Json.Flag(Json.Get(d, "italic")), Underline = Json.Flag(Json.Get(d, "underline")),
                    Spacing = Json.Num(Json.Get(d, "spacing")) };
            case "Fill": return new FillOp { X = X, Y = Y, W = W, H = H, Color = color };
            case "Shade": // std.app.19: opacity 0..1, clamped
                return new ShadeOp { X = X, Y = Y, W = W, H = H, Color = color, Alpha = Math.Max(0, Math.Min(1, Json.Num(Json.Get(d, "alpha")))) };
            case "Stroke":
                return new StrokeOp { X1 = Json.Num(Json.Get(d, "x1")), Y1 = Json.Num(Json.Get(d, "y1")), X2 = Json.Num(Json.Get(d, "x2")),
                    Y2 = Json.Num(Json.Get(d, "y2")), Color = color, Width = Json.Num(Json.Get(d, "width")) };
            case "Round":
                return new RoundOp { X = X, Y = Y, W = W, H = H, R = Json.Num(Json.Get(d, "r")), Color = color,
                    Alpha = Json.Num(Json.Get(d, "alpha")), Stroke = Json.Num(Json.Get(d, "stroke")) };
            case "Poly": return new PolyOp { Points = Pts(d), Color = color, Alpha = Json.Num(Json.Get(d, "alpha")) };
            case "Line": return new LineOp { Points = Pts(d), Color = color, Width = Json.Num(Json.Get(d, "width")) };
            case "Pic": return new PicOp { X = X, Y = Y, W = W, H = H, Src = Json.Text(Json.Get(d, "src")) };
            case "Bitmap":
                string id = Json.Text(Json.Get(d, "id"));
                Bitmaps.Store(id, (int)Json.Num(Json.Get(d, "pw")), (int)Json.Num(Json.Get(d, "ph")), Json.Text(Json.Get(d, "data")));
                return new BitmapOp { X = X, Y = Y, W = W, H = H, Id = id };
            case "Font":
                Fonts.Store(Json.Text(Json.Get(d, "id")), Json.Text(Json.Get(d, "data")));
                return null;
            case "Clip":
                var ra = Json.Get(d, "radii") as List<object>;
                double[] radii = null;
                if (ra != null && ra.Count == 4)
                {
                    radii = new double[4];
                    for (int k = 0; k < 4; k++) radii[k] = Math.Max(0, Json.Num(ra[k]));
                }
                return new ClipOp { X = X, Y = Y, W = W, H = H, Radii = radii };
            case "Unclip": return new UnclipOp();
            case "Cursor": return new CursorOp { X = X, Y = Y, W = W, H = H, Shape = Json.Text(Json.Get(d, "shape")) };
            case "Caret": return new CaretOp { X = X, Y = Y, H = Json.Num(Json.Get(d, "h")) };
            case "Tip": return new TipOp { X = X, Y = Y, W = W, H = H, Text = Json.Text(Json.Get(d, "text")) };
        }
        return null;
    }
}

/// Images sent as `Bitmap` ops, kept by id so a later view can omit the data (std.app.3),
/// and pictures loaded from files or URLs (`Pic`).
static class Bitmaps
{
    static readonly Dictionary<string, Image> images = new Dictionary<string, Image>();
    static readonly HashSet<string> loading = new HashSet<string>();

    public static Image Get(string id) { lock (images) { Image i; return images.TryGetValue(id, out i) ? i : null; } }

    /// Decodes `R, G, B, A` bytes (non-premultiplied); empty data keeps what `id` has.
    public static void Store(string id, int w, int h, string b64)
    {
        if (b64.Length == 0 || w <= 0 || h <= 0) return;
        byte[] px;
        try { px = Convert.FromBase64String(b64); } catch (FormatException) { return; }
        if (px.Length != w * h * 4) return;
        for (int i = 0; i < px.Length; i += 4) { byte r = px[i]; px[i] = px[i + 2]; px[i + 2] = r; } // RGBA -> BGRA
        var bmp = new Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppArgb);
        var data = bmp.LockBits(new Rectangle(0, 0, w, h), System.Drawing.Imaging.ImageLockMode.WriteOnly, bmp.PixelFormat);
        Marshal.Copy(px, 0, data.Scan0, px.Length);
        bmp.UnlockBits(data);
        lock (images) images[id] = bmp;
    }

    /// A picture by path or URL; a URL loads in the background and repaints `owner` when it arrives.
    public static Image Pic(string src, Control owner)
    {
        Image img = Get("pic:" + src);
        if (img != null) return img;
        lock (loading) { if (!loading.Add(src)) return null; }
        ThreadPool.QueueUserWorkItem(delegate
        {
            try
            {
                byte[] bytes = File.Exists(src) ? File.ReadAllBytes(src) : new WebClient().DownloadData(src);
                Image loaded = Image.FromStream(new MemoryStream(bytes));
                lock (images) images["pic:" + src] = loaded;
                owner.BeginInvoke((Action)owner.Invalidate);
            }
            catch (Exception) { }
        });
        return null;
    }
}

// ---- Canvas --------------------------------------------------------------

/// The window's scale: device pixels per point (dpi / 96). The canvas works in points.
static class Dpi
{
    public static double Scale = 1;
    public static bool Hover; // std.app.16: the last `view` carried "hover":true
    public static bool Hold; // std.app.58: the last `view` carried "hold":true

    [DllImport("user32.dll")] static extern bool SetProcessDpiAwarenessContext(IntPtr ctx);
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] static extern uint GetDpiForWindow(IntPtr hwnd);

    /// Per-monitor v2 where Windows has it (10 1703+), else system DPI awareness.
    public static void Aware()
    {
        try { if (SetProcessDpiAwarenessContext((IntPtr)(-4))) { Refresh(IntPtr.Zero); return; } }
        catch (EntryPointNotFoundException) { }
        catch (DllNotFoundException) { }
        try { SetProcessDPIAware(); } catch (Exception) { }
        Refresh(IntPtr.Zero);
    }

    /// Reads the scale for a window (or the screen when `hwnd` is zero).
    public static void Refresh(IntPtr hwnd)
    {
        double dpi = 0;
        try { if (hwnd != IntPtr.Zero) dpi = GetDpiForWindow(hwnd); }
        catch (EntryPointNotFoundException) { }
        catch (DllNotFoundException) { }
        if (dpi < 48)
        {
            using (var bmp = new Bitmap(1, 1))
            using (var g = Graphics.FromImage(bmp)) dpi = g.DpiX;
        }
        Scale = Math.Max(1, dpi / 96.0);
    }

    public static int Px(double points) { return (int)Math.Round(points * Scale); }
}

static class Fonts
{
    static readonly Dictionary<string, Font> cache = new Dictionary<string, Font>();
    public const float CellSize = 13;
    static string sans;
    static string mono;

    static bool Installed(string face)
    {
        using (var fonts = new InstalledFontCollection())
            foreach (FontFamily f in fonts.Families)
                if (string.Equals(f.Name, face, StringComparison.OrdinalIgnoreCase)) return true;
        return false;
    }

    /// The UI face (std.app.34): Segoe UI Variable Text when it is installed and the chosen renderer draws its
    /// bold and italic at the widths it measures (GDI+ did not for the variable font, ADR 1034), else Segoe UI.
    public static string Sans
    {
        get
        {
            if (sans == null)
            {
                sans = "Segoe UI";
                try { if (Installed("Segoe UI Variable Text") && TextMode.Agrees("Segoe UI Variable Text")) sans = "Segoe UI Variable Text"; }
                catch (Exception) { }
            }
            return sans;
        }
    }

    /// Cascadia Mono when it is installed, else Consolas.
    static string Mono
    {
        get
        {
            if (mono == null)
            {
                mono = "Consolas";
                try { if (Installed("Cascadia Mono")) mono = "Cascadia Mono"; } catch (Exception) { }
            }
            return mono;
        }
    }

    /// A web font sent as a `Font` op (std.app.3): its bytes, pinned where Windows reads them, and a collection
    /// that holds this file alone. Both stay for the whole process: Windows goes on using them for as long as
    /// anything is drawn in the font. A shared collection would mix the faces of one family: `web:<id>` of a
    /// bold file would draw in the regular face sent under another id.
    sealed class WebFont
    {
        public byte[] Bytes;
        public PrivateFontCollection Alone;
        public FontFamily Family;
    }
    static readonly Dictionary<string, WebFont> web = new Dictionary<string, WebFont>();
    /// Fonts that another file replaced under the same id: text may still be drawn in them.
    static readonly List<WebFont> replaced = new List<WebFont>();
    /// Files that Windows could not read, not to be asked for again.
    static readonly List<WebFont> refused = new List<WebFont>();
    /// Every collection in which Windows found no font. They are kept, not disposed: see `Load`.
    static readonly List<PrivateFontCollection> empty = new List<PrivateFontCollection>();

    /// Keeps a web font under `id`. Data that is empty or can't be read keeps what `id` has.
    public static void Store(string id, string b64)
    {
        if (b64.Length == 0) return;
        try
        {
            byte[] bytes = Convert.FromBase64String(b64);
            WebFont had, one = null;
            lock (web)
            {
                web.TryGetValue(id, out had);
                // A file is given to Windows once, whatever ids it is sent under and however often.
                foreach (WebFont f in web.Values) if (Same(f.Bytes, bytes)) one = f;
                foreach (WebFont f in replaced) if (Same(f.Bytes, bytes)) one = f;
                foreach (WebFont f in refused) if (Same(f.Bytes, bytes)) one = f;
            }
            if (one != null && one == had) return;
            if (one == null) one = Load(bytes);
            if (one == null || one.Family == null) return;
            lock (web)
            {
                if (had != null && !replaced.Contains(had)) replaced.Add(had);
                web[id] = one;
            }
            // Fonts made for this id before now are `sans` or the replaced file.
            lock (cache)
            {
                var old = new List<string>();
                foreach (string key in cache.Keys) if (key.StartsWith("web:" + id + "|", StringComparison.Ordinal)) old.Add(key);
                foreach (string key in old) cache.Remove(key);
            }
        }
        catch (Exception) { }
    }

    /// `bytes` as a font of its own, null when they are no font, with no family when Windows can't read them.
    /// After a file it can't read, Windows may find no font in the next good one either: in 1 start of 6 when the
    /// first one's collection is kept, in 5 of 6 when it is disposed. That collection stays empty, but the same
    /// file in another is read, at the third try at the latest where it was watched (PR 3598).
    static WebFont Load(byte[] bytes)
    {
        if (!IsFont(bytes)) return null;
        var one = new WebFont { Bytes = bytes };
        GCHandle pin = GCHandle.Alloc(bytes, GCHandleType.Pinned); // for good
        for (int n = 0; n < 8 && one.Family == null; n++)
        {
            one.Alone = new PrivateFontCollection();
            try
            {
                one.Alone.AddMemoryFont(pin.AddrOfPinnedObject(), bytes.Length);
                FontFamily[] its = one.Alone.Families;
                if (its.Length > 0) one.Family = its[0];
            }
            catch (Exception) { }
            if (one.Family == null) lock (web) { empty.Add(one.Alone); }
        }
        if (one.Family == null) lock (web) { refused.Add(one); }
        return one;
    }

    /// Whether `b` starts like a TrueType or OpenType file and holds every table it lists. Windows is not asked
    /// to read anything else.
    static bool IsFont(byte[] b)
    {
        if (b.Length < 12) return false;
        long kind = Number(b, 0);
        if (kind == 0x74746366) return true; // `ttcf`, a file of several fonts
        if (kind != 0x00010000 && kind != 0x4F54544F && kind != 0x74727565) return false; // or `OTTO` or `true`
        int tables = b[4] << 8 | b[5];
        if (tables == 0 || b.Length < 12 + tables * 16) return false;
        for (int t = 0; t < tables; t++)
            if (Number(b, 12 + t * 16 + 8) + Number(b, 12 + t * 16 + 12) > b.Length) return false;
        return true;
    }

    static long Number(byte[] b, int at)
    {
        return (long)b[at] << 24 | (long)b[at + 1] << 16 | (long)b[at + 2] << 8 | b[at + 3];
    }

    static bool Same(byte[] a, byte[] b)
    {
        if (a.Length != b.Length) return false;
        for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false;
        return true;
    }

    /// A style that `f` has, as near to `want` as it goes. A file with only a bold or italic face has no regular
    /// style, and Windows refuses to make a font in a style that is not there.
    static FontStyle StyleIn(FontFamily f, FontStyle want)
    {
        FontStyle line = want & FontStyle.Underline, face = want & ~FontStyle.Underline;
        foreach (FontStyle s in new[] { face, face | FontStyle.Bold, face | FontStyle.Italic, FontStyle.Bold | FontStyle.Italic, FontStyle.Regular })
            if (f.IsStyleAvailable(s)) return s | line;
        return want;
    }

    /// The family `web:<id>` draws in, "" when no font was stored under `id`. For WindowTest.cs.
    public static string WebFamily(string id)
    {
        WebFont f;
        lock (web) { return web.TryGetValue(id, out f) ? f.Family.Name : ""; }
    }

    static Dictionary<string, string> installed;

    /// The installed families, lower-cased, for std.app.28.
    static Dictionary<string, string> Installed()
    {
        if (installed == null)
        {
            var d = new Dictionary<string, string>();
            using (var all = new InstalledFontCollection())
                foreach (FontFamily ff in all.Families) d[ff.Name.ToLowerInvariant()] = ff.Name;
            installed = d;
        }
        return installed;
    }

    /// std.app.28: the host face (`mono`, `sans`, `serif`, `web:` id) or installed family a
    /// `font` names: a CSS `font-family` list resolves to its first installed family, else its
    /// first generic, else `sans`.
    public static string Resolve(string family)
    {
        if (family == "mono" || family == "sans" || family == "serif" || family.StartsWith("web:")) return family;
        string generic = null;
        foreach (string part in family.Split(','))
        {
            string f = part.Trim();
            if (f.Length >= 2 && (f[0] == '"' || f[0] == '\'') && f[f.Length - 1] == f[0]) f = f.Substring(1, f.Length - 2).Trim();
            if (f.Length == 0) continue;
            string low = f.ToLowerInvariant();
            if (low == "serif") { if (generic == null) generic = "serif"; }
            else if (low == "monospace" || low == "ui-monospace" || low == "mono") { if (generic == null) generic = "mono"; }
            else if (low == "sans-serif" || low == "system-ui" || low == "ui-sans-serif" || low == "sans") { if (generic == null) generic = "sans"; }
            else
            {
                string name;
                if (Installed().TryGetValue(low, out name)) return name;
            }
        }
        return generic ?? "sans";
    }

    /// Called from the window's thread, which draws, and the reader's, which measures.
    public static Font Get(string family0, double size, bool bold, bool italic, bool underline)
    {
        string family = Resolve(family0);
        float s = size > 0 ? (float)size : 13;
        string key = family + "|" + s + "|" + bold + italic + underline;
        lock (cache)
        {
            Font f;
            if (!cache.TryGetValue(key, out f))
            {
                FontStyle st = (bold ? FontStyle.Bold : 0) | (italic ? FontStyle.Italic : 0) | (underline ? FontStyle.Underline : 0);
                WebFont wf = null;
                if (family.StartsWith("web:")) lock (web) { web.TryGetValue(family.Substring(4), out wf); }
                if (wf != null) f = new Font(wf.Family, s, StyleIn(wf.Family, st), GraphicsUnit.Pixel);
                else
                {
                    string name = family == "sans" || family.StartsWith("web:") ? Sans : family == "serif" ? "Georgia" : family == "mono" ? Mono : family;
                    try { f = new Font(name, s, st, GraphicsUnit.Pixel); }
                    catch (ArgumentException) { f = new Font(name, s, FontStyle.Regular | (underline ? FontStyle.Underline : 0), GraphicsUnit.Pixel); }
                }
                cache[key] = f;
            }
            return f;
        }
    }

    public static Font Make(string face, float px, FontStyle st)
    {
        string key = "face|" + face + "|" + px + "|" + (int)st;
        lock (cache)
        {
            Font f;
            if (!cache.TryGetValue(key, out f))
            {
                f = new Font(face, px, st, GraphicsUnit.Pixel);
                cache[key] = f;
            }
            return f;
        }
    }

    /// The natural line height of `sans` at 13 points, whole points (std.app.34), like `cell_h` for `mono`.
    public static double SansLine()
    {
        Font f = Get("sans", CellSize, false, false, false);
        using (var bmp = new Bitmap(1, 1))
        using (var g = Graphics.FromImage(bmp))
            return Math.Ceiling(f.GetHeight(g));
    }
}

/// How text is drawn and measured (std.app.34). AIL_HOST_TEXT picks the variant while the choice is made by
/// capture: a = GDI+ ClearTypeGridFit (the first host), b = GDI+ AntiAliasGridFit, c = GDI+ AntiAlias with
/// TextContrast 0, d = GDI TextRenderer (what native Win32 programs get; whole-pixel positions).
static class TextMode
{
    public static readonly char Mode = Pick();

    static char Pick()
    {
        string v = Environment.GetEnvironmentVariable("AIL_HOST_TEXT");
        if (!string.IsNullOrEmpty(v) && "abcd".IndexOf(char.ToLowerInvariant(v[0])) >= 0) return char.ToLowerInvariant(v[0]);
        return 'a';
    }

    const TextFormatFlags Flags = TextFormatFlags.NoPadding | TextFormatFlags.NoPrefix | TextFormatFlags.PreserveGraphicsClipping |
                                  TextFormatFlags.Left | TextFormatFlags.Top | TextFormatFlags.SingleLine;

    public static void Apply(Graphics g)
    {
        switch (Mode)
        {
            case 'b': g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit; break;
            case 'c': g.TextRenderingHint = TextRenderingHint.AntiAlias; g.TextContrast = 0; break;
            default: g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit; break;
        }
    }

    /// The advance width in points, trailing spaces counted.
    public static float Width(Graphics g, string text, Font f)
    {
        if (Mode == 'd')
            return TextRenderer.MeasureText(g, text, f, new Size(int.MaxValue, int.MaxValue), Flags).Width;
        var fmt = new StringFormat(StringFormat.GenericTypographic);
        fmt.FormatFlags |= StringFormatFlags.MeasureTrailingSpaces;
        return g.MeasureString(text, f, 100000, fmt).Width;
    }

    /// Top of the ascent line for a `Str` at y: the ascent-to-descent box is centred in the line box (std.app.34).
    public static float Lead(Font f)
    {
        FontFamily ff = f.FontFamily;
        FontStyle st = f.Style;
        float em = ff.GetEmHeight(st);
        if (em <= 0) return 0;
        float line = ff.GetLineSpacing(st), glyphs = ff.GetCellAscent(st) + ff.GetCellDescent(st);
        return Math.Max(0, (line - glyphs) / 2 * f.Size / em);
    }

    /// std.app.36: `text` with `spacing` points added after each grapheme. Grapheme k sits at the unspaced
    /// advance of the text before it plus k * spacing, so the kerning of the unspaced layout is kept.
    public static void DrawSpaced(Graphics g, string text, Font f, Color c, float x, float y, double spacing)
    {
        if (spacing == 0 || text.Length < 2) { Draw(g, text, f, c, x, y); return; }
        TextElementEnumerator en = StringInfo.GetTextElementEnumerator(text);
        int k = 0;
        while (en.MoveNext())
        {
            string el = (string)en.Current;
            float before = en.ElementIndex == 0 ? 0 : Width(g, text.Substring(0, en.ElementIndex), f);
            Draw(g, el, f, c, x + before + (float)(k * spacing), y);
            k++;
        }
    }

    /// Draw `text` with its line box's top at (x, y) in the graphics' world space.
    public static void Draw(Graphics g, string text, Font f, Color c, float x, float y)
    {
        y += Lead(f);
        if (Mode != 'd')
        {
            using (var b = new SolidBrush(c))
                g.DrawString(text, f, b, x, y, StringFormat.GenericTypographic);
            return;
        }
        // TextRenderer ignores the world transform: draw in device space with a font of the device size.
        var p = new[] { new PointF(x, y) };
        g.TransformPoints(CoordinateSpace.Device, CoordinateSpace.World, p);
        float sc = g.Transform.Elements[0];
        Font df = Math.Abs(sc - 1) < 0.001f ? f : Fonts.Make(f.Name, f.Size * sc, f.Style);
        GraphicsState st = g.Save();
        g.ResetTransform();
        TextRenderer.DrawText(g, text, df, new Point((int)Math.Round(p[0].X), (int)Math.Round(p[0].Y)), c, Flags);
        g.Restore(st);
    }

    /// The width in px of the dark pixels of `text` drawn in `face`.
    static int Ink(string face, string text, FontStyle st, out float advance)
    {
        Font f = Fonts.Make(face, 13, st);
        using (var bmp = new Bitmap(300, 40))
        using (var g = Graphics.FromImage(bmp))
        {
            g.Clear(Color.White);
            Apply(g);
            advance = Width(g, text, f);
            Draw(g, text, f, Color.Black, 10, 8);
            int lo = int.MaxValue, hi = -1;
            for (int x = 0; x < bmp.Width; x++)
                for (int y = 0; y < bmp.Height; y++)
                    if (bmp.GetPixel(x, y).R < 200) { if (x < lo) lo = x; if (x > hi) hi = x; break; }
            return hi < lo ? 0 : hi - lo + 1;
        }
    }

    /// True when `face` is drawn at the widths it is measured at: how far the advance width exceeds the ink width
    /// (the side bearings) must be within 1 px for bold and italic of what it is for regular.
    public static bool Agrees(string face)
    {
        const string probe = "Hamburgefonstiv";
        float adv;
        int ink = Ink(face, probe, FontStyle.Regular, out adv);
        float regular = adv - ink;
        foreach (FontStyle st in new[] { FontStyle.Bold, FontStyle.Italic })
        {
            int w = Ink(face, probe, st, out adv);
            if (w == 0 || Math.Abs((adv - w) - regular) > 1) return false;
        }
        return ink > 0;
    }
}

// ---- Edge mode (std.app.25, std.app.33) ---------------------------------

/// What the host tells the app about its window controls while the app asks for edge mode:
/// three 46 x 32 point buttons at the top-right, so 138 points of room on the right.
// std.app.45: system notifications as a tray balloon (Windows 10 and 11 show it as a toast), from one
// NotifyIcon made on the form's thread the first time; it goes when the host exits.
static class Notify
{
    static NotifyIcon tray;

    public static void Post(Form form, string title, string body)
    {
        if (tray == null)
        {
            tray = new NotifyIcon();
            tray.Icon = form.Icon ?? SystemIcons.Application;
            tray.Text = form.Text.Length > 63 ? form.Text.Substring(0, 63) : form.Text;
            tray.Visible = true;
            Application.ApplicationExit += delegate { tray.Visible = false; tray.Dispose(); };
        }
        tray.ShowBalloonTip(5000, title.Length > 0 ? title : form.Text, body.Length > 0 ? body : " ", ToolTipIcon.None);
    }
}

static class EdgeMode
{
    public static bool On;
    public const double Right = 138, Top = 32;

    /// The `inset_*` members of `start` and `resize`, none outside edge mode (they read as 0), and
    /// `menu_bar` (std.app.50): whether the window shows the app's menu bar.
    public static object[] Insets()
    {
        if (!On) return new object[] { "menu_bar", true };
        return new object[] { "menu_bar", false, "inset_left", 0.0, "inset_top", Top, "inset_right", Right };
    }

    public static object[] Cat(object[] a, object[] b)
    {
        var l = new List<object>(a);
        l.AddRange(b);
        return l.ToArray();
    }
}

/// Minimise, maximise or restore, and close, drawn in the Windows 11 style at the window's top-right
/// while the app owns the title bar (std.app.33). Glyphs come from Segoe Fluent Icons (Segoe MDL2
/// Assets before Windows 11), or are drawn as lines when neither is installed.
class CaptionButtons : Control
{
    readonly Form form;
    readonly Look look;
    readonly string iconFont;
    readonly float scale;
    readonly int bw, bh;
    int hot = -1, down = -1;

    static readonly char[] Glyphs = { '', '', '', '' }; // minimise, maximise, restore, close

    public CaptionButtons(Form f, Look l)
    {
        form = f;
        look = l;
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer, true);
        TabStop = false;
        scale = (float)Dpi.Scale;
        bw = Dpi.Px(46);
        bh = Dpi.Px(32);
        Size = new Size(bw * 3, bh);
        Anchor = AnchorStyles.Top | AnchorStyles.Right;
        BackColor = l.Bg;
        iconFont = FindIconFont();
    }

    static string FindIconFont()
    {
        using (var fc = new InstalledFontCollection())
        {
            foreach (string want in new[] { "Segoe Fluent Icons", "Segoe MDL2 Assets" })
                foreach (FontFamily ff in fc.Families) if (ff.Name == want) return want;
        }
        return null;
    }

    int At(Point p) { return p.X < 0 || p.X >= Width || p.Y < 0 || p.Y >= Height ? -1 : p.X / bw; }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        base.OnMouseMove(e);
        int i = At(e.Location);
        if (i != hot) { hot = i; Invalidate(); }
    }

    protected override void OnMouseLeave(EventArgs e)
    {
        base.OnMouseLeave(e);
        hot = -1;
        Invalidate();
    }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        base.OnMouseDown(e);
        if (e.Button == MouseButtons.Left) { down = At(e.Location); Invalidate(); }
    }

    protected override void OnMouseUp(MouseEventArgs e)
    {
        base.OnMouseUp(e);
        int i = At(e.Location), was = down;
        down = -1;
        Invalidate();
        if (e.Button != MouseButtons.Left || i < 0 || i != was) return;
        if (i == 0) form.WindowState = FormWindowState.Minimized;
        else if (i == 1) form.WindowState = form.WindowState == FormWindowState.Maximized ? FormWindowState.Normal : FormWindowState.Maximized;
        else form.Close();
    }

    /// The caption strip the form shows now, so a canvas under it can repaint it.
    public static CaptionButtons Current;

    /// The canvas under the strip's top-left pixel, if any.
    CanvasView Under()
    {
        if (Parent == null) return null;
        Point at = Parent.PointToScreen(new Point(Left, Top));
        foreach (CanvasView c in CanvasView.All)
        {
            if (c.IsDisposed || !c.Visible || c.FindForm() != form) continue;
            Rectangle r = c.RectangleToScreen(c.ClientRectangle);
            if (r.Contains(at)) return c;
        }
        return null;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        // kksimp/ail#2304: the buttons are transparent over the app until hovered, as in Windows 11 apps,
        // so the strip shows the canvas under it rather than a block of the theme's colour.
        CanvasView under = Under();
        if (under != null)
        {
            GraphicsState st = g.Save();
            Point o = under.PointToScreen(Point.Empty), me = PointToScreen(Point.Empty);
            under.PaintInto(g, o.X - me.X, o.Y - me.Y, false);
            g.Restore(st);
        }
        else g.Clear(look.Bg);
        bool max = form.WindowState == FormWindowState.Maximized;
        for (int i = 0; i < 3; i++)
        {
            var cell = new Rectangle(i * bw, 0, bw, bh);
            Color glyph = look.Fg;
            if (i == hot || i == down)
            {
                bool press = i == down && i == hot;
                if (i == 2)
                {
                    using (var b = new SolidBrush(Color.FromArgb(press ? 230 : 255, 0xC4, 0x2B, 0x1C))) g.FillRectangle(b, cell);
                    glyph = Color.White;
                }
                else using (var b = new SolidBrush(Color.FromArgb(press ? 15 : 26, look.Fg))) g.FillRectangle(b, cell);
            }
            DrawGlyph(g, cell, i == 1 && max ? 2 : i == 2 ? 3 : i, glyph);
        }
    }

    /// `kind`: 0 minimise, 1 maximise, 2 restore, 3 close.
    void DrawGlyph(Graphics g, Rectangle cell, int kind, Color c)
    {
        if (iconFont != null)
        {
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
            using (var f = new Font(iconFont, 10f, FontStyle.Regular, GraphicsUnit.Point))
            using (var b = new SolidBrush(c))
            using (var fmt = new StringFormat { Alignment = StringAlignment.Center, LineAlignment = StringAlignment.Center })
                g.DrawString(Glyphs[kind].ToString(), f, b, cell, fmt);
            return;
        }
        // No icon font: lines, 10 points across, one device pixel wide.
        int s = (int)Math.Round(10 * scale) , cx = cell.X + cell.Width / 2, cy = cell.Y + cell.Height / 2;
        int x0 = cx - s / 2, y0 = cy - s / 2;
        using (var p = new Pen(c, 1f))
        {
            g.SmoothingMode = SmoothingMode.None;
            if (kind == 0) g.DrawLine(p, x0, cy, x0 + s, cy);
            else if (kind == 1) g.DrawRectangle(p, x0, y0, s, s);
            else if (kind == 2)
            {
                int d = (int)Math.Round(2 * scale);
                g.DrawRectangle(p, x0, y0 + d, s - d, s - d);
                g.DrawLines(p, new[] { new Point(x0 + d, y0 + d), new Point(x0 + d, y0), new Point(x0 + s, y0), new Point(x0 + s, y0 + s - d), new Point(x0 + s - d, y0 + s - d) });
            }
            else
            {
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.DrawLine(p, x0, y0, x0 + s, y0 + s);
                g.DrawLine(p, x0 + s, y0, x0, y0 + s);
            }
        }
    }
}

class CanvasView : Control
{
    public string CanvasId = "";
    public List<Op> Ops = new List<Op>();
    Size reported = Size.Empty;
    /// std.gfx3d.9: the child window the program's GPU presents to, when this canvas has one.
    public GpuWindow Gpu;

    /// Every live canvas, for the caption strip (kksimp/ail#2304).
    public static readonly List<CanvasView> All = new List<CanvasView>();

    /// Where device space starts while a paint is drawn into another control's Graphics; 0, 0 otherwise.
    static float originX, originY;

    public CanvasView()
    {
        SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer |
                 ControlStyles.Selectable | ControlStyles.ResizeRedraw, true);
        TabStop = true;
        BackColor = Color.White; // replaced by the tree's first fill when the canvas is built
        All.Add(this);
    }

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        Backdrop.Add(Handle);
    }

    protected override void Dispose(bool disposing)
    {
        All.Remove(this);
        base.Dispose(disposing);
    }

    /// Resets the world transform to device space, offset to this paint's origin.
    public static void Home(Graphics g)
    {
        g.ResetTransform();
        if (originX != 0 || originY != 0) g.TranslateTransform(originX, originY);
    }

    public static Color Rgb(int c) { return Color.FromArgb((c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff); }

    /// The monospace cell size a cell-based layout uses (std.app.5).
    public static void CellMetrics(out double w, out double h)
    {
        Font f = Fonts.Get("mono", Fonts.CellSize, false, false, false);
        using (var bmp = new Bitmap(1, 1))
        using (var g = Graphics.FromImage(bmp))
        {
            TextMode.Apply(g);
            w = TextMode.Width(g, "M", f);
            h = Math.Ceiling(f.GetHeight(g));
        }
    }

    /// Forgets the reported size so the next layout reports again (after a scale change).
    public void ReportAgain() { reported = Size.Empty; OnSizeChanged(EventArgs.Empty); }

    protected override void OnSizeChanged(EventArgs e)
    {
        base.OnSizeChanged(e);
        if (Size != reported && Width > 0 && Height > 0)
        {
            reported = Size;
            double cw, ch;
            CellMetrics(out cw, out ch);
            Outbox.Send("resize", EdgeMode.Cat(new object[] { "id", CanvasId, "dx", Width / Dpi.Scale, "dy", Height / Dpi.Scale, "cell_w", cw, "cell_h", ch, "screen_w", ScreenInfo.W, "screen_h", ScreenInfo.H, "scale", Dpi.Scale, "sans_line", Fonts.SansLine() }, EdgeMode.Insets()));
        }
    }

    /// Fills the device-pixel rectangle a point rectangle covers: edges rounded, smoothing off, so
    /// neighbouring fills never leave a seam and never blur.
    /// std.app.37: the clip rectangle with a circular radius per corner (tl, tr, br, bl); radii that overlap on a
    /// side are scaled down together, as CSS does. GDI+ clips have hard (not anti-aliased) edges.
    static GraphicsPath RoundedClip(ClipOp c)
    {
        double[] r = (double[])c.Radii.Clone();
        double f = 1;
        if (r[0] + r[1] > c.W && r[0] + r[1] > 0) f = Math.Min(f, c.W / (r[0] + r[1]));
        if (r[3] + r[2] > c.W && r[3] + r[2] > 0) f = Math.Min(f, c.W / (r[3] + r[2]));
        if (r[0] + r[3] > c.H && r[0] + r[3] > 0) f = Math.Min(f, c.H / (r[0] + r[3]));
        if (r[1] + r[2] > c.H && r[1] + r[2] > 0) f = Math.Min(f, c.H / (r[1] + r[2]));
        for (int i = 0; i < 4; i++) r[i] *= f;
        float x = (float)c.X, y = (float)c.Y, w = (float)c.W, h = (float)c.H;
        var p = new GraphicsPath();
        // Each corner is an arc of its quarter circle, or a point when its radius is 0; GDI+ joins them with lines.
        if (r[0] > 0) p.AddArc(x, y, (float)(2 * r[0]), (float)(2 * r[0]), 180, 90); else p.AddLine(x, y, x, y);
        if (r[1] > 0) p.AddArc(x + w - (float)(2 * r[1]), y, (float)(2 * r[1]), (float)(2 * r[1]), 270, 90); else p.AddLine(x + w, y, x + w, y);
        if (r[2] > 0) p.AddArc(x + w - (float)(2 * r[2]), y + h - (float)(2 * r[2]), (float)(2 * r[2]), (float)(2 * r[2]), 0, 90); else p.AddLine(x + w, y + h, x + w, y + h);
        if (r[3] > 0) p.AddArc(x, y + h - (float)(2 * r[3]), (float)(2 * r[3]), (float)(2 * r[3]), 90, 90); else p.AddLine(x, y + h, x, y + h);
        p.CloseFigure();
        return p;
    }

    static void FillSnapped(Graphics g, Brush b, double x, double y, double w, double h, double s)
    {
        int l = (int)Math.Round(x * s), t = (int)Math.Round(y * s);
        int r = (int)Math.Round((x + w) * s), bt = (int)Math.Round((y + h) * s);
        if (r <= l || bt <= t) return;
        Home(g); // the clip is in device space already
        g.FillRectangle(b, l, t, r - l, bt - t);
        g.ScaleTransform((float)s, (float)s);
    }

    /// An axis-aligned stroke centred on the device pixels its width covers, so it stays crisp.
    static double SnapLine(double v, double width, double s)
    {
        double d = v * s;
        return (Math.Max(1, Math.Round(width * s)) % 2 == 1 ? Math.Floor(d) + 0.5 : Math.Round(d)) / s;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        PaintInto(e.Graphics, 0, 0, true);
        // The strip shows what was just drawn under it.
        CaptionButtons cap = CaptionButtons.Current;
        if (cap != null && !cap.IsDisposed && cap.Visible)
        {
            Rectangle strip = RectangleToClient(cap.RectangleToScreen(cap.ClientRectangle));
            if (strip.IntersectsWith(e.ClipRectangle)) cap.Invalidate();
        }
    }

    /// Draws the canvas with its top-left at (ox, oy) in g's device space. `own` is false when the caption
    /// strip draws the canvas under it: no `vsync` then.
    public void PaintInto(Graphics g, int ox, int oy, bool own)
    {
        originX = ox; originY = oy;
        try { PaintOps(g, own); }
        finally { originX = 0; originY = 0; }
    }

    /// The ops alone, on clear pixels and one pixel to a point: what lies over a GPU window.
    double overlayScale = 1;

    public void PaintOverlay(Graphics g, double scale)
    {
        overlayScale = scale;
        originX = 0; originY = 0;
        PaintOps(g, false, true);
    }

    void PaintOps(Graphics g, bool own, bool overlay = false)
    {
        if (overlay) g.Clear(Color.Transparent);
        else if (originX == 0 && originY == 0) g.Clear(BackColor);
        else using (var bg = new SolidBrush(BackColor)) { g.ResetTransform(); g.FillRectangle(bg, originX, originY, ClientSize.Width, ClientSize.Height); }
        double s = overlay ? overlayScale : Dpi.Scale;
        // Rectangles stay pixel-exact, slanted lines are anti-aliased; text per TextMode (std.app.34).
        TextMode.Apply(g);
        // ClearType needs the colour under the text, which an overlay does not have.
        if (overlay) g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;
        g.SmoothingMode = SmoothingMode.None;
        g.PixelOffsetMode = PixelOffsetMode.Half;
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        if (!overlay) Surfaces.Draw(CanvasId, g, ClientSize); // std.gfx.8: the shared frame under the ops
        Home(g);
        g.ScaleTransform((float)s, (float)s);
        var saved = new Stack<GraphicsState>();
        foreach (Op op in Ops)
        {
            var fill = op as FillOp;
            if (fill != null)
            {
                using (var b = new SolidBrush(Rgb(fill.Color))) FillSnapped(g, b, fill.X, fill.Y, fill.W, fill.H, s);
                continue;
            }
            var shade = op as ShadeOp;
            if (shade != null)
            {
                Color c = Rgb(shade.Color);
                using (var b = new SolidBrush(Color.FromArgb((int)Math.Round(shade.Alpha * 255), c))) FillSnapped(g, b, shade.X, shade.Y, shade.W, shade.H, s);
                continue;
            }
            var str = op as StrOp;
            if (str != null)
            {
                TextMode.DrawSpaced(g, str.Text, Fonts.Get(str.Font, str.Size, str.Bold, str.Italic, str.Underline), Rgb(str.Fg),
                                    (float)str.X, (float)str.Y, str.Spacing);
                continue;
            }
            var stroke = op as StrokeOp;
            if (stroke != null)
            {
                double sw = stroke.Width > 0 ? stroke.Width : 1;
                double x1 = stroke.X1, y1 = stroke.Y1, x2 = stroke.X2, y2 = stroke.Y2;
                if (y1 == y2) { y1 = y2 = SnapLine(y1, sw, s); }
                else if (x1 == x2) { x1 = x2 = SnapLine(x1, sw, s); }
                using (var p = new Pen(Rgb(stroke.Color), (float)sw))
                {
                    g.SmoothingMode = SmoothingMode.AntiAlias;
                    g.DrawLine(p, (float)x1, (float)y1, (float)x2, (float)y2);
                    g.SmoothingMode = SmoothingMode.None;
                }
                continue;
            }
            // std.app.32: anti-aliased shapes, pixel corners at integer coordinates as in cairo and AppKit.
            var rnd = op as RoundOp;
            var poly = op as PolyOp;
            var line = op as LineOp;
            if (rnd != null || poly != null || line != null)
            {
                var smoothing = g.SmoothingMode;
                var offset = g.PixelOffsetMode;
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.PixelOffsetMode = PixelOffsetMode.None;
                if (rnd != null) DrawRound(g, rnd);
                else if (poly != null && poly.Points.Length >= 6)
                {
                    var pts = new PointF[poly.Points.Length / 2];
                    for (int i = 0; i < pts.Length; i++) pts[i] = new PointF(poly.Points[i * 2], poly.Points[i * 2 + 1]);
                    using (var b = new SolidBrush(Tint(poly.Color, poly.Alpha))) g.FillPolygon(b, pts, FillMode.Winding);
                }
                else if (line != null && line.Points.Length >= 4)
                {
                    var pts = new PointF[line.Points.Length / 2];
                    for (int i = 0; i < pts.Length; i++) pts[i] = new PointF(line.Points[i * 2], line.Points[i * 2 + 1]);
                    using (var p = new Pen(Rgb(line.Color), line.Width > 0 ? (float)line.Width : 1))
                    {
                        p.StartCap = LineCap.Round; p.EndCap = LineCap.Round; p.LineJoin = LineJoin.Round;
                        g.DrawLines(p, pts);
                    }
                }
                g.SmoothingMode = smoothing;
                g.PixelOffsetMode = offset;
                continue;
            }
            var pic = op as PicOp;
            var bm = op as BitmapOp;
            if (pic != null || bm != null)
            {
                double x = pic != null ? pic.X : bm.X, y = pic != null ? pic.Y : bm.Y;
                double w = pic != null ? pic.W : bm.W, h = pic != null ? pic.H : bm.H;
                Image img = pic != null ? Bitmaps.Pic(pic.Src, this) : Bitmaps.Get(bm.Id);
                if (img != null)
                {
                    // Pixel art blown up by a whole number of 4x or more stays sharp; everything else is smoothed.
                    double rx = w * s / img.Width, ry = h * s / img.Height;
                    bool crisp = rx >= 4 && ry >= 4 && Math.Abs(rx - Math.Round(rx)) < 0.001 && Math.Abs(ry - Math.Round(ry)) < 0.001;
                    g.InterpolationMode = crisp ? InterpolationMode.NearestNeighbor : InterpolationMode.HighQualityBicubic;
                    g.DrawImage(img, new RectangleF((float)x, (float)y, (float)w, (float)h));
                }
                else using (var b = new SolidBrush(Color.FromArgb(0xe8, 0xe8, 0xe8)))
                    FillSnapped(g, b, x, y, w, h, s);
                continue;
            }
            var clip = op as ClipOp;
            if (clip != null)
            {
                saved.Push(g.Save());
                if (clip.Radii != null && clip.Radii[0] + clip.Radii[1] + clip.Radii[2] + clip.Radii[3] > 0)
                {
                    using (GraphicsPath cp = RoundedClip(clip))
                        g.SetClip(cp, CombineMode.Intersect);
                }
                else g.SetClip(new RectangleF((float)clip.X, (float)clip.Y, (float)clip.W, (float)clip.H), CombineMode.Intersect);
                continue;
            }
            if (op is UnclipOp && saved.Count > 0) g.Restore(saved.Pop());
        }
        if (Surfaces.Has(CanvasId) && own)
        {
            Surfaces.Text(CanvasId, g, ClientSize);
            // Once this paint has reached the screen: wait for the compositor, poll the pads, answer `vsync`.
            string id = CanvasId;
            BeginInvoke((Action)delegate { Surfaces.Vsync(id); });
        }
    }

    static Color Tint(int rgb, double alpha)
    {
        double a = Math.Min(Math.Max(alpha, 0), 1);
        Color c = Rgb(rgb);
        return Color.FromArgb((int)Math.Round(a * 255), c.R, c.G, c.B);
    }

    // A rounded rectangle, radius at most half the shorter side; a stroke is centred on the edge (std.app.32).
    static void DrawRound(Graphics g, RoundOp r)
    {
        float x = (float)r.X, y = (float)r.Y, w = (float)r.W, h = (float)r.H;
        float rr = (float)Math.Min(Math.Max(r.R, 0), Math.Min(r.W, r.H) / 2);
        float d = rr * 2;
        using (var path = new GraphicsPath())
        {
            if (rr <= 0) path.AddRectangle(new RectangleF(x, y, w, h));
            else
            {
                path.AddArc(x, y, d, d, 180, 90);
                path.AddArc(x + w - d, y, d, d, 270, 90);
                path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
                path.AddArc(x, y + h - d, d, d, 90, 90);
                path.CloseFigure();
            }
            if (r.Stroke > 0)
                using (var p = new Pen(Tint(r.Color, r.Alpha), (float)r.Stroke)) g.DrawPath(p, path);
            else
                using (var b = new SolidBrush(Tint(r.Color, r.Alpha))) g.FillPath(b, path);
        }
    }

    protected override bool IsInputKey(Keys k) { return true; }

    object[] ModArgs(params object[] more)
    {
        var l = new List<object>(more);
        Keys m = Control.ModifierKeys;
        l.AddRange(new object[] { "ctrl", (m & Keys.Control) != 0, "alt", (m & Keys.Alt) != 0, "shift", (m & Keys.Shift) != 0,
                                  "meta", (Control.ModifierKeys & Keys.LWin) != 0 });
        return l.ToArray();
    }

    static string ButtonName(MouseButtons b)
    {
        return b == MouseButtons.Left ? "left" : b == MouseButtons.Right ? "right" : "other";
    }

    // std.app.27 (ADR 0983): `down` before `click`, `up` on release, `move` while held;
    // Capture keeps them on this canvas until the button is released.
    /// The canvas whose pressed button has not been released yet, and which button (for `BeginDrag`).
    public static CanvasView Held;
    MouseButtons heldButton;

    /// The window manager took over a press (a window drag from the app's strip) and swallowed the
    /// release, so say it to the app: its `down` needs an `up` (std.app.27).
    public void ReleaseHeld()
    {
        if (Held != this) return;
        Held = null;
        Capture = false;
        Point p = PointToClient(Cursor.Position);
        Outbox.Send("up", ModArgs("id", CanvasId, "x", p.X / Dpi.Scale, "y", p.Y / Dpi.Scale, "text", ButtonName(heldButton), "clicks", 0));
    }

    protected override void OnMouseDown(MouseEventArgs e)
    {
        base.OnMouseDown(e);
        Focus();
        Capture = true;
        Held = this;
        TakePointer(); // std.app.58: a press takes the pointer again
        heldButton = e.Button;
        Outbox.Send("down", ModArgs("id", CanvasId, "x", e.X / Dpi.Scale, "y", e.Y / Dpi.Scale, "text", ButtonName(e.Button), "clicks", Math.Min(Math.Max(e.Clicks, 1), 3)));
        Outbox.Send("click", ModArgs("id", CanvasId, "x", e.X / Dpi.Scale, "y", e.Y / Dpi.Scale, "text", ButtonName(e.Button), "clicks", Math.Min(Math.Max(e.Clicks, 1), 3)));
    }

    protected override void OnMouseUp(MouseEventArgs e)
    {
        base.OnMouseUp(e);
        Capture = false;
        if (Held == this) Held = null;
        Outbox.Send("up", ModArgs("id", CanvasId, "x", e.X / Dpi.Scale, "y", e.Y / Dpi.Scale, "text", ButtonName(e.Button), "clicks", 0));
    }

    // `move` while a button is held (std.app.27) or while the app asked for hover (std.app.16):
    // at most one per 16 ms, carrying the last position.
    DateTime lastMove = DateTime.MinValue;
    Point pending;
    bool hasPending;
    System.Windows.Forms.Timer flush;

    void SendMove(Point p)
    {
        lastMove = DateTime.Now;
        hasPending = false;
        Outbox.Send("move", "id", CanvasId, "x", p.X / Dpi.Scale, "y", p.Y / Dpi.Scale);
    }

    // std.app.41-42 (ADR 1629): the pointer's shape and the tooltip of the last Cursor and Tip ops under it.
    ToolTip tips;
    string tipShown;

    void UpdatePointer(Point p)
    {
        double x = p.X / Dpi.Scale, y = p.Y / Dpi.Scale;
        string shape = "default", tip = null;
        foreach (Op op in Ops)
        {
            var c = op as CursorOp;
            if (c != null && x >= c.X && x < c.X + c.W && y >= c.Y && y < c.Y + c.H) shape = c.Shape;
            var t = op as TipOp;
            if (t != null && x >= t.X && x < t.X + t.W && y >= t.Y && y < t.Y + t.H) tip = t.Text;
        }
        Cursor want = CursorFor(shape);
        if (Cursor != want) Cursor = want;
        if (tip != tipShown)
        {
            if (tips == null) tips = new ToolTip();
            tips.SetToolTip(this, tip ?? "");
            tipShown = tip;
        }
    }

    /// After a new view: the shape and tooltip under a pointer that has not moved.
    public void RecheckPointer()
    {
        Point p = PointToClient(Control.MousePosition);
        if (ClientRectangle.Contains(p)) UpdatePointer(p);
    }

    /// The WinForms cursor nearest a CSS `cursor` name; the arrow for one it does not have.
    static Cursor CursorFor(string shape)
    {
        switch (shape)
        {
            case "text": return Cursors.IBeam;
            case "pointer": case "grab": case "grabbing": return Cursors.Hand;
            case "crosshair": return Cursors.Cross;
            case "move": return Cursors.SizeAll;
            case "not-allowed": return Cursors.No;
            case "col-resize": return Cursors.VSplit;
            case "row-resize": return Cursors.HSplit;
            case "ew-resize": return Cursors.SizeWE;
            case "ns-resize": return Cursors.SizeNS;
            case "help": return Cursors.Help;
            case "wait": return Cursors.WaitCursor;
            default: return Cursors.Default;
        }
    }

    // std.app.58: the held pointer is hidden, clipped to the canvas and put back in its middle after
    // each movement, which `move` reports as `dx` and `dy`.
    public static CanvasView Holder;
    public static bool Due; // newly asked for and not yet taken

    public static CanvasView First(Control under)
    {
        var found = under as CanvasView;
        if (found != null && found.Visible) return found;
        foreach (Control c in under.Controls)
        {
            found = First(c);
            if (found != null) return found;
        }
        return null;
    }
    Point heldAt, middle;
    int movedX, movedY;

    public void TakePointer()
    {
        Form f = FindForm();
        if (Holder != null || !Dpi.Hold || f == null || Form.ActiveForm != f || Width < 2 || Height < 2) return;
        Holder = this;
        Due = false;
        heldAt = PointToClient(Control.MousePosition);
        middle = new Point(Width / 2, Height / 2);
        System.Windows.Forms.Cursor.Hide();
        System.Windows.Forms.Cursor.Clip = RectangleToScreen(ClientRectangle);
        System.Windows.Forms.Cursor.Position = PointToScreen(middle);
    }

    /// At a window's opening the pointer is taken once the window has the keyboard.
    public static void TakeDue(Control form)
    {
        if (!Due) return;
        CanvasView first = First(form);
        if (first != null) first.TakePointer();
    }

    public static void LetPointerGo()
    {
        if (Holder == null) return;
        Holder = null;
        System.Windows.Forms.Cursor.Clip = Rectangle.Empty;
        System.Windows.Forms.Cursor.Show();
    }

    void SendHeld()
    {
        lastMove = DateTime.Now;
        Outbox.Send("move", "id", CanvasId, "x", heldAt.X / Dpi.Scale, "y", heldAt.Y / Dpi.Scale,
            "dx", movedX / Dpi.Scale, "dy", movedY / Dpi.Scale);
        movedX = movedY = 0;
    }

    protected override void OnMouseMove(MouseEventArgs e)
    {
        base.OnMouseMove(e);
        if (Holder == this)
        {
            if (e.Location == middle) return; // the movement that put it back
            movedX += e.X - middle.X;
            movedY += e.Y - middle.Y;
            System.Windows.Forms.Cursor.Position = PointToScreen(middle);
            if ((DateTime.Now - lastMove).TotalMilliseconds >= 16) { SendHeld(); return; }
            if (flush == null) flush = MakeFlush();
            if (!flush.Enabled) flush.Start();
            return;
        }
        UpdatePointer(e.Location);
        if (e.Button == MouseButtons.None && !Dpi.Hover) return;
        if ((DateTime.Now - lastMove).TotalMilliseconds >= 16) { SendMove(e.Location); return; }
        pending = e.Location;
        hasPending = true;
        if (flush == null) flush = MakeFlush();
        if (!flush.Enabled) flush.Start();
    }

    System.Windows.Forms.Timer MakeFlush()
    {
        var t = new System.Windows.Forms.Timer { Interval = 16 };
        t.Tick += delegate { t.Stop(); if (movedX != 0 || movedY != 0) SendHeld(); else if (hasPending) SendMove(pending); };
        return t;
    }

    protected override void OnMouseLeave(EventArgs e)
    {
        base.OnMouseLeave(e);
        hasPending = false;
        if (Dpi.Hover) Outbox.Send("leave", "id", CanvasId);
    }

    protected override void OnMouseWheel(MouseEventArgs e)
    {
        base.OnMouseWheel(e);
        // Positive when the content should move up (scrolling down); one notch is 48 px.
        Outbox.Send("scroll", ModArgs("id", CanvasId, "x", e.X / Dpi.Scale, "y", e.Y / Dpi.Scale, "dx", 0.0, "dy", -e.Delta / 120.0 * 48));
    }

    public static string KeyName(Keys k)
    {
        switch (k)
        {
            case Keys.Enter: return "enter";
            case Keys.Tab: return "tab";
            case Keys.Back: return "backspace";
            case Keys.Delete: return "delete";
            case Keys.Insert: case Keys.Help: return "insert";
            case Keys.Escape: return "escape";
            case Keys.Up: return "up";
            case Keys.Down: return "down";
            case Keys.Left: return "left";
            case Keys.Right: return "right";
            case Keys.Home: return "home";
            case Keys.End: return "end";
            case Keys.PageUp: return "pageup";
            case Keys.PageDown: return "pagedown";
        }
        if (k >= Keys.F1 && k <= Keys.F12) return "f" + (k - Keys.F1 + 1);
        return null;
    }

    // std.app.20 (ADR 0956): `repeat` for a key already held, `code` the platform key code (the virtual key),
    // and `keyup` on release with the same name.
    readonly HashSet<int> heldKeys = new HashSet<int>();
    int lastCode;
    bool lastRepeat;

    [DllImport("user32.dll")] static extern uint MapVirtualKey(uint code, uint mapType);

    /// The name of a released key: a special key's name, else its unshifted character.
    static string ReleasedName(Keys k)
    {
        string n = KeyName(k);
        if (n != null) return n;
        if (k == Keys.Space) return " ";
        if (k >= Keys.A && k <= Keys.Z) return ((char)('a' + (k - Keys.A))).ToString();
        uint c = MapVirtualKey((uint)k, 2) & 0x7fffffff;
        return c > 0x20 ? char.ToLowerInvariant((char)c).ToString() : null;
    }

    protected override void OnKeyUp(KeyEventArgs e)
    {
        base.OnKeyUp(e);
        heldKeys.Remove((int)e.KeyCode);
        string name = ReleasedName(e.KeyCode);
        if (name == null) return;
        Outbox.Send("keyup", ModArgs("id", CanvasId, "text", name, "code", (int)e.KeyCode));
    }

    protected override void OnKeyDown(KeyEventArgs e)
    {
        base.OnKeyDown(e);
        lastCode = (int)e.KeyCode;
        lastRepeat = !heldKeys.Add(lastCode);
        // std.app.23 (ADR 0978): Control-V brings the clipboard's text as `paste`.
        if (e.Control && !e.Alt && e.KeyCode == Keys.V && Clipboard.ContainsText())
        {
            e.SuppressKeyPress = true;
            e.Handled = true;
            Outbox.Send("paste", ModArgs("id", CanvasId, "text", Clipboard.GetText()));
            return;
        }
        string name = KeyName(e.KeyCode);
        bool chord = e.Control || e.Alt;
        if (name == null && chord)
        {
            // The unshifted character while Control is held (std.ui.7).
            Keys c = e.KeyCode;
            if (c >= Keys.A && c <= Keys.Z) name = ((char)('a' + (c - Keys.A))).ToString();
            else if (c >= Keys.D0 && c <= Keys.D9) name = ((char)('0' + (c - Keys.D0))).ToString();
        }
        if (name == null) return;
        e.SuppressKeyPress = true;
        e.Handled = true;
        Outbox.Send("key", ModArgs("id", CanvasId, "text", name, "repeat", lastRepeat, "code", lastCode));
    }

    /// The first half of a surrogate pair (an emoji from Win+. or an input method), until the second comes.
    char highHalf;

    protected override void OnKeyPress(KeyPressEventArgs e)
    {
        base.OnKeyPress(e);
        if (e.KeyChar < ' ' || e.KeyChar == 0x7f) return;
        e.Handled = true;
        if (char.IsHighSurrogate(e.KeyChar)) { highHalf = e.KeyChar; return; }
        string text = e.KeyChar.ToString();
        if (char.IsLowSurrogate(e.KeyChar))
        {
            if (highHalf == 0) return;
            text = new string(new[] { highHalf, e.KeyChar });
        }
        highHalf = (char)0;
        Outbox.Send("key", ModArgs("id", CanvasId, "text", text, "repeat", lastRepeat, "code", lastCode));
    }

    // std.app.44 (ADR 1631): the input method's composition window opens at the canvas's Caret op. Windows
    // input methods draw the composition themselves and commit through WM_CHAR, so no `compose` is sent.
    [DllImport("imm32.dll")] static extern IntPtr ImmGetContext(IntPtr hWnd);
    [DllImport("imm32.dll")] static extern bool ImmReleaseContext(IntPtr hWnd, IntPtr hIMC);
    [DllImport("imm32.dll")] static extern bool ImmSetCompositionWindow(IntPtr hIMC, ref CompositionForm form);
    [StructLayout(LayoutKind.Sequential)]
    struct CompositionForm { public int Style; public int X, Y; public int Left, Top, Right, Bottom; }

    public void PlaceIme()
    {
        CaretOp c = null;
        foreach (Op op in Ops) { var k = op as CaretOp; if (k != null) c = k; }
        if (c == null || !IsHandleCreated || !Focused) return;
        IntPtr imc = ImmGetContext(Handle);
        if (imc == IntPtr.Zero) return;
        var f = new CompositionForm { Style = 2 /* CFS_POINT */, X = (int)(c.X * Dpi.Scale), Y = (int)(c.Y * Dpi.Scale) };
        ImmSetCompositionWindow(imc, ref f);
        ImmReleaseContext(Handle, imc);
    }

    protected override void OnGotFocus(EventArgs e)
    {
        base.OnGotFocus(e);
        PlaceIme();
    }
}

// ---- Shared surfaces and gamepads (std.gfx.6-8, std.gfx.11) -------------------

/// A frame buffer the program shares with the host (std.gfx.8, ADR 1044): a named file mapping the
/// program made; `count` buffers of `stride` by `h` bytes follow `offset` unused bytes.
class Mapped
{
    public IntPtr Base, View;
    public int W, H, Stride, Count, Current;
    public bool Smooth; // a 3-D view's picture: smoothed when scaled
    public Stopwatch Since = Stopwatch.StartNew();
    public List<object> Texts = new List<object>();
}

/// std.gfx3d.9 (ADR 1692): a child window of a canvas that the program draws with its own swapchain,
/// so no pixel passes through this process. The canvas's ops would be hidden under it, so the host draws
/// them into a mapping the program blends over each frame: premultiplied BGRA, two buffers, and a number
/// that grows each time they change. The child is disabled, so the mouse reaches the canvas.
class GpuWindow : Control
{
    IntPtr pixels, view_;
    double scale = 1; // frame pixels for each point of the canvas (std.gfx3d.36)
    int w, h, stride, buf;
    uint gen;
    public bool Stale;
    /// A `gpupresented` that came while the canvas was not in the tree, still to be answered.
    public bool Owed;
    readonly System.Diagnostics.Stopwatch since = System.Diagnostics.Stopwatch.StartNew();

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
    static extern IntPtr OpenFileMappingA(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr MapViewOfFile(IntPtr map, uint access, uint hi, uint lo, UIntPtr bytes);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("kernel32.dll")] static extern bool UnmapViewOfFile(IntPtr view);
    [DllImport("kernel32.dll")] static extern void RtlMoveMemory(IntPtr to, IntPtr from, UIntPtr bytes);
    [DllImport("dwmapi.dll")] static extern int DwmFlush();

    GpuWindow()
    {
        SetStyle(ControlStyles.Opaque | ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint, true);
        Enabled = false;
        Dock = DockStyle.Fill;
    }

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        Backdrop.Add(Handle);
    }

    // The swapchain owns these pixels. Only room it has not reached yet is asked for here: the whole window
    // when it opens, and the strip it gained when it grew (std.app.57).
    protected override void OnPaint(PaintEventArgs e)
    {
        if (!Backdrop.Chosen.HasValue) return;
        using (var b = new SolidBrush(Backdrop.Chosen.Value)) e.Graphics.FillRectangle(b, e.ClipRectangle);
    }
    protected override void OnPaintBackground(PaintEventArgs e) { }

    static void Reply(string id, double dt, string text) { Outbox.Send("vsync", "id", id, "dx", dt, "text", text); }

    /// `{"t":"gpuwin",...}` with the fields of a `surface` line: the mapping is the overlay's.
    /// Runs on the form's thread; `v` is null when there is no such canvas.
    public static void Attach(CanvasView v, object obj)
    {
        string id = Json.Text(Json.Get(obj, "id")), name = Json.Text(Json.Get(obj, "name"));
        int w = (int)Json.Num(Json.Get(obj, "w")), h = (int)Json.Num(Json.Get(obj, "h"));
        int stride = (int)Json.Num(Json.Get(obj, "stride")), offset = (int)Json.Num(Json.Get(obj, "offset"));
        IntPtr view = IntPtr.Zero;
        if (v != null && name.Length > 0 && w > 0 && h > 0 && stride >= w * 4 && offset >= 0 && (int)Json.Num(Json.Get(obj, "count")) == 2)
        {
            IntPtr map = OpenFileMappingA(6 /* FILE_MAP_READ | FILE_MAP_WRITE */, false, name);
            if (map != IntPtr.Zero)
            {
                view = MapViewOfFile(map, 6, 0, 0, (UIntPtr)(ulong)((long)stride * h * 2 + offset));
                CloseHandle(map);
            }
        }
        if (view == IntPtr.Zero) { Reply(id, 0, "nowindow"); return; }
        double sc = Json.Num(Json.Get(obj, "scale"));
        // A view that comes back at another size keeps its window, and with it the picture (ADR 1902).
        GpuWindow g = v.Gpu ?? new GpuWindow();
        if (g.view_ != IntPtr.Zero) UnmapViewOfFile(g.view_);
        g.pixels = (IntPtr)(view.ToInt64() + offset); g.view_ = view; g.scale = sc > 0 ? sc : 1;
        g.w = w; g.h = h; g.stride = stride; g.buf = 0; g.gen = 0; g.Want = -1;
        if (v.Gpu == null) { v.Gpu = g; v.Controls.Add(g); }
        IntPtr hwnd = g.Handle; // makes the window
        g.Overlay(v);
        Reply(id, 0, "win32 " + hwnd.ToInt64().ToString(CultureInfo.InvariantCulture) + " " + g.buf + " -");
    }

    void Overlay(CanvasView v)
    {
        using (var img = new Bitmap(w, h, PixelFormat.Format32bppPArgb))
        {
            using (var gr = Graphics.FromImage(img)) v.PaintOverlay(gr, scale);
            BitmapData d = img.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppPArgb);
            buf = 1 - buf;
            long to = pixels.ToInt64() + (long)buf * stride * h;
            for (int y = 0; y < h; y++)
                RtlMoveMemory((IntPtr)(to + (long)y * stride), (IntPtr)(d.Scan0.ToInt64() + (long)y * d.Stride), (UIntPtr)(uint)(w * 4));
            img.UnlockBits(d);
        }
        gen++;
        Stale = false;
    }

    /// std.gfx3d.10: a program that goes over to copied frames sends a `surface` line, which takes the window away.
    public static void Remove(CanvasView v)
    {
        if (v == null || v.Gpu == null) return;
        v.Controls.Remove(v.Gpu);
        v.Gpu.Free();
        v.Gpu = null;
        v.Invalidate();
    }

    /// The stamp of the ops a `gpuask` waits for, -1 for none (std.gfx3d.54).
    public int Want = -1;

    /// `{"t":"gpuask","id":I,"stamp":N}` (std.gfx3d.54): once the canvas has the ops stamped N, which may
    /// come after this line, draw them into the overlay and say which buffer holds them, so that the
    /// program blends them over the frame they belong to.
    public static void Asked(CanvasView v, string id, int stamp)
    {
        if (v == null || v.Gpu == null) return;
        v.Gpu.Want = stamp;
        Due(v, id);
    }

    /// Answers a waiting `gpuask` when the canvas's ops end with its stamp: a clear shade of no size.
    public static void Due(CanvasView v, string id)
    {
        if (v == null || v.Gpu == null || v.Gpu.Want < 0) return;
        GpuWindow g = v.Gpu;
        int have = -1;
        foreach (Op op in v.Ops) { var s = op as ShadeOp; if (s != null && s.W == 0 && s.H == 0) have = s.Color; }
        if (have != g.Want) return;
        g.Want = -1;
        if (g.Stale) g.Overlay(v);
        uint gen = g.gen; // a local: CS1690 on a field of a Control
        Reply(id, 0, "o " + gen.ToString(CultureInfo.InvariantCulture) + " " + g.buf);
    }

    public void Free()
    {
        Dispose();
        if (view_ != IntPtr.Zero) UnmapViewOfFile(view_);
        view_ = IntPtr.Zero;
    }

    /// `{"t":"gpupresented"}`: bring the overlay up to date, wait for the compositor and ask for the next frame.
    public static void Presented(CanvasView v, string id)
    {
        if (v == null || v.Gpu == null) return;
        GpuWindow g = v.Gpu;
        if (g.Stale) g.Overlay(v);
        long t0 = g.since.ElapsedMilliseconds;
        try { if (DwmFlush() != 0) Thread.Sleep(Math.Max(0, 16 - (int)(g.since.ElapsedMilliseconds - t0))); }
        catch (Exception) { Thread.Sleep(Math.Max(0, 16 - (int)(g.since.ElapsedMilliseconds - t0))); }
        Pads.Poll();
        double dt = g.since.Elapsed.TotalSeconds;
        g.since.Reset(); g.since.Start();
        uint gen = g.gen; // a local: CS1690 on a field of a Control
        Reply(id, dt, "w " + gen.ToString(CultureInfo.InvariantCulture) + " " + g.buf);
    }
}

static class Surfaces
{
    static readonly Dictionary<string, Mapped> maps = new Dictionary<string, Mapped>();

    [DllImport("kernel32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
    static extern IntPtr OpenFileMappingA(uint access, bool inherit, string name);
    [DllImport("kernel32.dll", SetLastError = true)]
    static extern IntPtr MapViewOfFile(IntPtr map, uint access, uint hi, uint lo, UIntPtr bytes);
    [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr h);
    [DllImport("dwmapi.dll")] static extern int DwmFlush();

    public static bool Has(string id) { lock (maps) return maps.ContainsKey(id); }
    internal static Mapped Get(string id) { lock (maps) { Mapped m; return maps.TryGetValue(id, out m) ? m : null; } }

    /// `{"t":"surface","id":I,"w":W,"h":H,"stride":S,"offset":O,"count":N,"name":NAME}`: map it.
    /// False when it cannot be mapped; the program then sees no `vsync` and fails with `no_host`.
    public static bool Attach(object obj)
    {
        string id = Json.Text(Json.Get(obj, "id")), name = Json.Text(Json.Get(obj, "name"));
        int w = (int)Json.Num(Json.Get(obj, "w")), h = (int)Json.Num(Json.Get(obj, "h"));
        int stride = (int)Json.Num(Json.Get(obj, "stride")), count = Math.Max((int)Json.Num(Json.Get(obj, "count")), 1);
        int offset = (int)Json.Num(Json.Get(obj, "offset"));
        long bytes = (long)stride * h * count + offset;
        if (name.Length == 0 || w <= 0 || h <= 0 || stride < w * 4 || offset < 0 || bytes <= 0) return false;
        IntPtr map = OpenFileMappingA(4 /* FILE_MAP_READ */, false, name);
        if (map == IntPtr.Zero) return false;
        IntPtr view = MapViewOfFile(map, 4, 0, 0, (UIntPtr)(ulong)bytes);
        CloseHandle(map); // the view keeps the section alive
        if (view == IntPtr.Zero) return false;
        lock (maps) maps[id] = new Mapped { Base = (IntPtr)(view.ToInt64() + offset), View = view, W = w, H = h, Stride = stride, Count = count, Smooth = Json.Flag(Json.Get(obj, "smooth")) };
        return true;
    }

    /// Drops the mapping `old` of canvas `id`, which a newer one may have replaced by now. Runs on the form's thread, so no draw is reading it.
    public static void Remove(string id, Mapped old)
    {
        if (old == null) return;
        lock (maps) { Mapped m; if (maps.TryGetValue(id, out m) && m == old) maps.Remove(id); }
        if (old.View != IntPtr.Zero) UnmapViewOfFile(old.View);
        old.View = IntPtr.Zero;
    }

    [DllImport("kernel32.dll")] static extern bool UnmapViewOfFile(IntPtr view);

    /// `{"t":"present","id":I,"buf":K}`: show buffer K at the next draw.
    public static void Present(string id, int buf)
    {
        Mapped m = Get(id);
        if (m == null) return;
        m.Current = Math.Min(Math.Max(buf, 0), m.Count - 1);
    }

    /// `{"t":"text","id":I,"items":[...]}` (std.gfx.7): text drawn over the surface.
    public static void SetText(string id, List<object> items)
    {
        Mapped m = Get(id);
        if (m != null) m.Texts = items ?? new List<object>();
    }

    // The mapping holds R, G, B, A bytes and Windows draws B, G, R, x. GDI+ can swap them as it draws
    // (a colour matrix), but that took 130 ms for a 1080p picture, so the host makes the picture at the
    // canvas's size itself and hands it to GDI, which only copies it. Both are on the form's thread.
    static IntPtr made = IntPtr.Zero;
    static long room;

    [DllImport("gdi32.dll")] static extern int SaveDC(IntPtr dc);
    [DllImport("gdi32.dll")] static extern bool RestoreDC(IntPtr dc, int saved);
    [DllImport("gdi32.dll")] static extern int SelectClipRgn(IntPtr dc, IntPtr region);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr thing);
    [DllImport("gdi32.dll")] static extern bool GdiFlush();
    [DllImport("gdi32.dll")]
    static extern int StretchDIBits(IntPtr dc, int x, int y, int cw, int ch, int sx, int sy, int w, int h,
                                    IntPtr bits, int[] info, uint use, uint rop);

    /// Draws buffer `Current` as the whole canvas and leaves `g` unscaled. A 2-D surface is scaled
    /// without smoothing, so pixel art stays square. A 3-D view's (`"smooth":true`, std.gfx3d.36) is
    /// smoothed when its size differs from the canvas's. At the canvas's own size both are copied
    /// pixel for pixel.
    public static unsafe void Draw(string id, Graphics g, Size size)
    {
        Mapped m = Get(id);
        if (m == null || size.Width <= 0 || size.Height <= 0) return;
        CanvasView.Home(g); // device space, at the canvas's origin (the caption strip draws it offset)
        long bytes = (long)size.Width * size.Height * 4;
        if (bytes > room)
        {
            if (made != IntPtr.Zero) Marshal.FreeHGlobal(made);
            made = IntPtr.Zero; room = 0;
            made = Marshal.AllocHGlobal(new IntPtr(bytes));
            room = bytes;
        }
        uint* from = (uint*)(m.Base.ToInt64() + (long)m.Current * m.Stride * m.H);
        uint* to = (uint*)made;
        bool exact = size.Width == m.W && size.Height == m.H;
        if (m.Smooth && !exact) Smooth(from, m.Stride / 4, m.W, m.H, to, size.Width, size.Height);
        else Nearest(from, m.Stride / 4, m.W, m.H, to, size.Width, size.Height);
        // A BITMAPINFOHEADER: 32 bits, rows from the top.
        int[] info = { 40, size.Width, -size.Height, 1 | (32 << 16), 0, 0, 0, 0, 0, 0 };
        // GDI knows neither GDI+'s move nor its clip, so both are handed over.
        int left, top;
        using (Matrix move = g.Transform) { left = (int)move.OffsetX; top = (int)move.OffsetY; }
        IntPtr clip = IntPtr.Zero;
        using (Region held = g.Clip)
            if (!held.IsInfinite(g)) clip = held.GetHrgn(g);
        IntPtr dc = g.GetHdc();
        try
        {
            int saved = SaveDC(dc);
            if (clip != IntPtr.Zero) SelectClipRgn(dc, clip);
            StretchDIBits(dc, left, top, size.Width, size.Height, 0, 0, size.Width, size.Height, made, info, 0,
                          0x00CC0020 /* SRCCOPY */);
            RestoreDC(dc, saved);
            GdiFlush();
        }
        finally
        {
            g.ReleaseHdc(dc);
            if (clip != IntPtr.Zero) DeleteObject(clip);
        }
    }

    /// `from` (w by h, `row` pixels to a row) over `to` (cw by ch), each pixel the source pixel its
    /// middle falls in, red and blue swapped.
    static unsafe void Nearest(uint* from, int row, int w, int h, uint* to, int cw, int ch)
    {
        for (int y = 0; y < ch; y++)
        {
            uint* a = from + (long)((2 * y + 1) * (long)h / (2 * ch)) * row;
            uint* d = to + (long)y * cw;
            for (int x = 0; x < cw; x++)
            {
                uint p = a[w == cw ? x : (int)((2 * x + 1) * (long)w / (2 * cw))];
                d[x] = 0xFF000000u | ((p & 0xFF) << 16) | (p & 0xFF00) | ((p >> 16) & 0xFF);
            }
        }
    }

    /// The same with each pixel mixed from the four source pixels around its middle, in 256ths.
    static unsafe void Smooth(uint* from, int row, int w, int h, uint* to, int cw, int ch)
    {
        long step = ((long)w << 16) / cw, down = ((long)h << 16) / ch;
        for (int y = 0; y < ch; y++)
        {
            long v = Math.Max(y * down + down / 2 - 32768, 0);
            int high = (int)(v >> 16);
            uint fy = (uint)(v >> 8) & 255;
            uint* a = from + (long)high * row, b = from + (long)Math.Min(high + 1, h - 1) * row;
            uint* d = to + (long)y * cw;
            for (int x = 0; x < cw; x++)
            {
                long u = Math.Max(x * step + step / 2 - 32768, 0);
                int col = (int)(u >> 16), next = Math.Min(col + 1, w - 1);
                uint fx = (uint)(u >> 8) & 255;
                uint p = a[col], q = a[next], r = b[col], s = b[next];
                // Red and blue mixed in one go, green in another.
                uint e = (((p & 0xFF00FF) * (256 - fx) + (q & 0xFF00FF) * fx) >> 8) & 0xFF00FF;
                uint f = (((r & 0xFF00FF) * (256 - fx) + (s & 0xFF00FF) * fx) >> 8) & 0xFF00FF;
                uint rb = ((e * (256 - fy) + f * fy) >> 8) & 0xFF00FF;
                e = (((p & 0xFF00) * (256 - fx) + (q & 0xFF00) * fx) >> 8) & 0xFF00;
                f = (((r & 0xFF00) * (256 - fx) + (s & 0xFF00) * fx) >> 8) & 0xFF00;
                uint mixed = ((e * (256 - fy) + f * fy) >> 8) & 0xFF00;
                d[x] = 0xFF000000u | (rb << 16) | mixed | (rb >> 16);
            }
        }
    }

    /// The text items, positioned in surface pixels and scaled with the canvas.
    public static void Text(string id, Graphics g, Size size)
    {
        Mapped m = Get(id);
        if (m == null || m.Texts.Count == 0) return;
        g.ResetTransform();
        g.TextRenderingHint = TextRenderingHint.ClearTypeGridFit;
        double sx = (double)size.Width / m.W;
        foreach (object t in m.Texts)
        {
            double sz = Json.Num(Json.Get(t, "size")); if (sz <= 0) sz = 12;
            using (var f = new Font("Consolas", (float)(sz * sx), FontStyle.Regular, GraphicsUnit.Pixel))
            using (var b = new SolidBrush(CanvasView.Rgb((int)Json.Num(Json.Get(t, "color")))))
                g.DrawString(Json.Text(Json.Get(t, "s")), f, b, (float)(Json.Num(Json.Get(t, "x")) * sx),
                             (float)(Json.Num(Json.Get(t, "y")) * sx), StringFormat.GenericTypographic);
        }
    }

    /// After a drawn frame: wait for the compositor (so the program is paced by the display), poll the pads,
    /// and answer `vsync` (`dx` the seconds since the last one, `text` the buffer shown).
    public static void Vsync(string id)
    {
        Mapped m = Get(id);
        if (m == null) return;
        long t0 = m.Since.ElapsedMilliseconds;
        try { if (DwmFlush() != 0) Thread.Sleep(Math.Max(0, 16 - (int)(m.Since.ElapsedMilliseconds - t0))); }
        catch (Exception) { Thread.Sleep(Math.Max(0, 16 - (int)(m.Since.ElapsedMilliseconds - t0))); }
        Pads.Poll();
        double dt = m.Since.Elapsed.TotalSeconds;
        m.Since.Reset(); m.Since.Start();
        Outbox.Send("vsync", "id", id, "dx", dt, "text", m.Current.ToString(CultureInfo.InvariantCulture));
    }
}

/// The input reports of Sony's pads, which XInput does not show (std.gfx.11). No calls to Windows: pad-check.ps1
/// reads reports through it with no pad.
static class SonyPad
{
    /// DualShock 4 (both, and its wireless adapter), DualSense and DualSense Edge.
    public static bool Is(uint vendor, uint product)
    {
        return vendor == 0x054C && (product == 0x05C4 || product == 0x09CC || product == 0x0BA0 || product == 0x0CE6 || product == 0x0DF2);
    }

    /// A report as the state `Pads` sends, or null for one that holds no buttons and sticks.
    public static string State(uint product, byte[] r)
    {
        bool sense = product == 0x0CE6 || product == 0x0DF2;
        int stick, face, trigger; // where the four stick bytes, the two button bytes and the two trigger bytes start
        if (sense && r.Length == 64 && r[0] == 0x01) { stick = 1; face = 8; trigger = 5; }  // DualSense, USB
        else if (sense && r.Length >= 11 && r[0] == 0x31) { stick = 2; face = 9; trigger = 6; }             // DualSense, Bluetooth in full
        else if (!sense && r.Length >= 12 && r[0] == 0x11) { stick = 3; face = 7; trigger = 10; }           // DualShock 4, Bluetooth in full
        else if (r.Length >= 10 && r[0] == 0x01) { stick = 1; face = 5; trigger = 8; }                      // DualShock 4, and either in brief over Bluetooth
        else return null;
        return string.Format(CultureInfo.InvariantCulture, "{0},{1:0.000},{2:0.000},{3:0.000},{4:0.000},{5:0.000},{6:0.000}",
            Bits(r[face], r[face + 1]),
            Pads.Stick(Axis(r[stick], 1), 7849), Pads.Stick(Axis(r[stick + 1], -1), 7849),
            Pads.Stick(Axis(r[stick + 2], 1), 8689), Pads.Stick(Axis(r[stick + 3], -1), 8689),
            Pads.Trigger(r[trigger]), Pads.Trigger(r[trigger + 1]));
    }

    /// A stick byte, 128 at rest, on XInput's scale; `sign` -1 turns down-positive into up-positive.
    static short Axis(byte b, int sign)
    {
        return (short)(sign * Math.Max(-32767, (b - 128) * 32767 / 127));
    }

    static int Bits(byte first, byte second)
    {
        // The directions: 0 is up and they go round by eighths, 8 none.
        int[] hat = { 1024, 1024 | 8192, 8192, 2048 | 8192, 2048, 2048 | 4096, 4096, 1024 | 4096 };
        int o = (first & 15) < 8 ? hat[first & 15] : 0;
        if ((first & 0x20) != 0) o |= 1;    // cross: A
        if ((first & 0x40) != 0) o |= 2;    // circle: B
        if ((first & 0x10) != 0) o |= 4;    // square: X
        if ((first & 0x80) != 0) o |= 8;    // triangle: Y
        if ((second & 0x01) != 0) o |= 16;  // L1
        if ((second & 0x02) != 0) o |= 32;  // R1
        if ((second & 0x10) != 0) o |= 64;  // share or create
        if ((second & 0x20) != 0) o |= 128; // options
        if ((second & 0x40) != 0) o |= 256; // L3
        if ((second & 0x80) != 0) o |= 512; // R3
        return o;
    }
}

/// Sony's pads through raw input: Windows sends this window their reports. Made and used on the window's thread.
sealed class RawPads : NativeWindow
{
    [StructLayout(LayoutKind.Sequential)]
    struct Wanted { public ushort Page, Usage; public uint Flags; public IntPtr Target; }

    [DllImport("user32.dll")] static extern bool RegisterRawInputDevices(Wanted[] wanted, uint count, uint size);
    [DllImport("user32.dll")] static extern uint GetRawInputData(IntPtr input, uint command, byte[] data, ref uint size, uint header);
    [DllImport("user32.dll", EntryPoint = "GetRawInputDeviceInfoW")] static extern uint DeviceInfo(IntPtr device, uint command, byte[] data, ref uint size);

    const int WM_INPUT_DEVICE_CHANGE = 0x00FE, WM_INPUT = 0x00FF;

    sealed class Device { public IntPtr Handle; public uint Product; public string State; }

    static readonly List<Device> devices = new List<Device>(); // Sony's pads, in the order they were seen
    static RawPads window;

    public static void Listen()
    {
        if (window != null) return;
        window = new RawPads();
        try
        {
            window.CreateHandle(new CreateParams { Parent = (IntPtr)(-3) }); // a window of messages only
            var wanted = new Wanted[2];
            for (int i = 0; i < 2; i++)
                // Generic desktop: joystick (4) and gamepad (5); also while in the background, and told of removals.
                wanted[i] = new Wanted { Page = 1, Usage = (ushort)(4 + i), Flags = 0x100 | 0x2000, Target = window.Handle };
            RegisterRawInputDevices(wanted, 2, (uint)Marshal.SizeOf(typeof(Wanted)));
        }
        catch (Exception) { }
    }

    /// The state of each pad that has reported.
    public static void AddStates(List<string> to)
    {
        foreach (Device d in devices) if (d.State != null) to.Add(d.State);
    }

    static Device Find(IntPtr handle)
    {
        foreach (Device d in devices) if (d.Handle == handle) return d;
        var info = new byte[32];
        uint size = 32;
        BitConverter.GetBytes(size).CopyTo(info, 0);
        uint got = DeviceInfo(handle, 0x2000000b, info, ref size);
        if (got == 0 || got == uint.MaxValue || BitConverter.ToUInt32(info, 4) != 2) return null;
        uint vendor = BitConverter.ToUInt32(info, 8), product = BitConverter.ToUInt32(info, 12);
        if (!SonyPad.Is(vendor, product)) return null;
        var made = new Device { Handle = handle, Product = product };
        devices.Add(made);
        return made;
    }

    protected override void WndProc(ref Message m)
    {
        if (m.Msg == WM_INPUT_DEVICE_CHANGE && m.WParam.ToInt64() == 2)
        {
            IntPtr gone = m.LParam;
            devices.RemoveAll(delegate(Device d) { return d.Handle == gone; });
        }
        else if (m.Msg == WM_INPUT) Take(m.LParam);
        base.WndProc(ref m);
    }

    // RAWINPUT on x64: a header of 24 bytes (type, size, device, wParam), then a HID report's size, count and bytes.
    static void Take(IntPtr input)
    {
        const uint Header = 24;
        uint size = 0;
        GetRawInputData(input, 0x10000003, null, ref size, Header);
        if (size < Header + 8 || size > 65536) return;
        var data = new byte[size];
        if (GetRawInputData(input, 0x10000003, data, ref size, Header) != (uint)data.Length) return;
        if (BitConverter.ToUInt32(data, 0) != 2) return;
        Device d = Find((IntPtr)BitConverter.ToInt64(data, 8));
        if (d == null) return;
        int each = BitConverter.ToInt32(data, 24), count = BitConverter.ToInt32(data, 28);
        for (int i = 0; i < count && each > 0 && 32 + (i + 1) * each <= data.Length; i++)
        {
            var report = new byte[each];
            Array.Copy(data, 32 + i * each, report, 0, each);
            string state = SonyPad.State(d.Product, report);
            if (state != null) d.State = state;
        }
    }
}

/// Gamepads for std.gfx (std.gfx.11): XInput polled with each drawn frame, and a `pad` event when a
/// pad's state changes. `text` is `buttons,lx,ly,rx,ry,lt,rt` with the bits of `pad_bit`; sticks are
/// -1..1 (right and up positive), triggers 0..1. Connected pads are numbered from 0: XInput's in slot order,
/// then Sony's (`RawPads`).
static class Pads
{
    [StructLayout(LayoutKind.Sequential)]
    struct XState { public uint Packet; public ushort Buttons; public byte LT, RT; public short LX, LY, RX, RY; }

    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern uint Get14(uint user, out XState s);
    [DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern uint Get910(uint user, out XState s);

    // std.gfx.17
    [StructLayout(LayoutKind.Sequential)]
    struct XVibration { public ushort Low, High; }

    [DllImport("xinput1_4.dll", EntryPoint = "XInputSetState")] static extern uint Set14(uint user, ref XVibration v);
    [DllImport("xinput9_1_0.dll", EntryPoint = "XInputSetState")] static extern uint Set910(uint user, ref XVibration v);

    static readonly List<uint> slots = new List<uint>(); // the XInput slot of each connected pad
    static readonly System.Threading.Timer[] stops = new System.Threading.Timer[4];

    static void Shake(uint slot, double low, double high)
    {
        var v = new XVibration { Low = (ushort)(Math.Max(0, Math.Min(low, 1)) * 65535), High = (ushort)(Math.Max(0, Math.Min(high, 1)) * 65535) };
        if (dll == 1) Set14(slot, ref v);
        else if (dll == 2) Set910(slot, ref v);
    }

    public static void Rumble(int pad, double low, double high, int ms)
    {
        uint slot;
        lock (slots)
        {
            // `slots` is written by Poll on the window's thread.
            if (pad < 0 || pad >= slots.Count || dll <= 0) return;
            slot = slots[pad];
        }
        if (stops[slot] != null) stops[slot].Dispose();
        stops[slot] = null;
        if (ms <= 0) { Shake(slot, 0, 0); return; }
        Shake(slot, low, high);
        stops[slot] = new System.Threading.Timer(delegate { Shake(slot, 0, 0); }, null, ms, System.Threading.Timeout.Infinite);
    }

    static int dll = 0; // 0 unknown, 1 xinput1_4, 2 xinput9_1_0, -1 none
    static readonly List<string> last = new List<string>();
    static readonly List<string> lastKinds = new List<string>();

    static bool Read(uint slot, out XState s)
    {
        s = new XState();
        if (dll == 0)
        {
            try { XState t; Get14(0, out t); dll = 1; }
            catch (DllNotFoundException) { dll = 2; }
            catch (EntryPointNotFoundException) { dll = 2; }
        }
        if (dll == 2)
        {
            try { XState t; Get910(0, out t); }
            catch (DllNotFoundException) { dll = -1; }
            catch (EntryPointNotFoundException) { dll = -1; }
        }
        if (dll < 0) return false;
        return (dll == 1 ? Get14(slot, out s) : Get910(slot, out s)) == 0;
    }

    public static double Stick(short v, int dead)
    {
        double a = Math.Min(Math.Abs((double)v), 32767);
        if (a <= dead) return 0;
        double r = (a - dead) / (32767 - dead);
        return v < 0 ? -r : r;
    }

    static int Bits(ushort b)
    {
        int o = 0;
        if ((b & 0x1000) != 0) o |= 1;      // A
        if ((b & 0x2000) != 0) o |= 2;      // B
        if ((b & 0x4000) != 0) o |= 4;      // X
        if ((b & 0x8000) != 0) o |= 8;      // Y
        if ((b & 0x0100) != 0) o |= 16;     // LB
        if ((b & 0x0200) != 0) o |= 32;     // RB
        if ((b & 0x0020) != 0) o |= 64;     // back
        if ((b & 0x0010) != 0) o |= 128;    // start
        if ((b & 0x0040) != 0) o |= 256;    // L3
        if ((b & 0x0080) != 0) o |= 512;    // R3
        if ((b & 0x0001) != 0) o |= 1024;   // up
        if ((b & 0x0002) != 0) o |= 2048;   // down
        if ((b & 0x0004) != 0) o |= 4096;   // left
        if ((b & 0x0008) != 0) o |= 8192;   // right
        return o;
    }

    public static double Trigger(byte t) { return t < 30 ? 0 : (t - 30) / 225.0; }

    static System.Windows.Forms.Timer timer;

    /// std.app.59: read 60 times a second while the app asks, surface or not. On the window's thread.
    public static void Ask(bool on)
    {
        if (on && timer == null)
        {
            timer = new System.Windows.Forms.Timer { Interval = 16 };
            timer.Tick += delegate { Poll(); };
            timer.Start();
        }
        else if (!on && timer != null)
        {
            timer.Dispose();
            timer = null;
        }
    }

    public static void Poll()
    {
        var now = new List<string>();
        var found = new List<uint>();
        for (uint slot = 0; slot < 4; slot++)
        {
            XState s;
            if (!Read(slot, out s)) continue;
            found.Add(slot);
            now.Add(string.Format(CultureInfo.InvariantCulture, "{0},{1:0.000},{2:0.000},{3:0.000},{4:0.000},{5:0.000},{6:0.000}",
                Bits(s.Buttons), Stick(s.LX, 7849), Stick(s.LY, 7849), Stick(s.RX, 8689), Stick(s.RY, 8689), Trigger(s.LT), Trigger(s.RT)));
        }
        lock (slots) { slots.Clear(); slots.AddRange(found); }
        int xinput = now.Count;
        RawPads.Listen();
        RawPads.AddStates(now);
        for (int i = 0; i < now.Count; i++)
        {
            // std.gfx.17: XInput shows only Xbox-style pads; the kind goes before the first state.
            string kind = i < xinput ? "kind,xbox" : "kind,playstation";
            bool renamed = i >= lastKinds.Count || lastKinds[i] != kind;
            if (!renamed && last[i] == now[i]) continue;
            if (renamed) Outbox.Send("pad", "id", i.ToString(CultureInfo.InvariantCulture), "text", kind);
            if (i < last.Count) { last[i] = now[i]; lastKinds[i] = kind; } else { last.Add(now[i]); lastKinds.Add(kind); }
            Outbox.Send("pad", "id", i.ToString(CultureInfo.InvariantCulture), "text", now[i]);
        }
        while (last.Count > now.Count)
        {
            int i = last.Count - 1;
            last.RemoveAt(i);
            lastKinds.RemoveAt(i);
            Outbox.Send("pad", "id", i.ToString(CultureInfo.InvariantCulture), "text", "");
        }
    }
}

// ---- Look ----------------------------------------------------------------

/// The background the app chose for its window (std.app.57), or none.
///
/// Room a window has just gained is on screen before the program that owns it has drawn there, and Windows
/// fills it with the brush of the window's class: white, in every class Windows Forms makes. So the brush
/// is the chosen color too.
static class Backdrop
{
    public static Color? Chosen;
    static IntPtr brush = IntPtr.Zero;
    static readonly List<IntPtr> windows = new List<IntPtr>();

    const int GCLP_HBRBACKGROUND = -10;
    const int COLOR_WINDOW = 5;
    [DllImport("user32.dll", EntryPoint = "SetClassLongPtrW")] static extern IntPtr SetClassLongPtr(IntPtr hwnd, int index, IntPtr value);
    [DllImport("user32.dll")] static extern bool IsWindow(IntPtr hwnd);
    [DllImport("gdi32.dll")] static extern IntPtr CreateSolidBrush(int bgr);
    [DllImport("gdi32.dll")] static extern bool DeleteObject(IntPtr thing);

    /// A window that shows room it has not drawn: the form, a canvas, a GPU's child window.
    public static void Add(IntPtr hwnd)
    {
        windows.RemoveAll(delegate (IntPtr w) { return !IsWindow(w); });
        windows.Add(hwnd);
        if (Chosen.HasValue) SetClassLongPtr(hwnd, GCLP_HBRBACKGROUND, brush);
    }

    public static void Set(Color? c)
    {
        if (c == Chosen) return;
        Chosen = c;
        IntPtr old = brush;
        brush = c.HasValue ? CreateSolidBrush(c.Value.R | (c.Value.G << 8) | (c.Value.B << 16)) : IntPtr.Zero;
        // Windows Forms' own classes have the window color's brush, which is given as its number plus one.
        foreach (IntPtr w in windows)
            if (IsWindow(w)) SetClassLongPtr(w, GCLP_HBRBACKGROUND, c.HasValue ? brush : (IntPtr)(COLOR_WINDOW + 1));
        if (old != IntPtr.Zero) DeleteObject(old);
    }
}

/// The window's colors, taken from the background the app chose (std.app.57), else from its own first
/// canvas fill (its bar or page background), so native controls and the title bar match what the app draws.
class Look
{
    public Color Bg, Fg, FieldBg, FieldHot, Accent;
    public bool Dark;

    public static Look From(Node tree)
    {
        Color? bg = Backdrop.Chosen ?? FirstFill(tree);
        return Over(bg.HasValue ? bg.Value : Color.FromArgb(0xf3, 0xf3, 0xf3));
    }

    /// The look of controls sitting on a surface of colour `c`.
    public static Look Over(Color c)
    {
        bool dark = c.GetBrightness() < 0.5f;
        var l = new Look { Bg = c, Dark = dark };
        l.Fg = dark ? Color.FromArgb(0xf2, 0xf2, 0xf7) : Color.FromArgb(0x1f, 0x1f, 0x1f);
        l.FieldBg = Mix(c, dark ? Color.White : Color.FromArgb(0xff, 0xff, 0xff), dark ? 0.10f : 1f);
        l.FieldHot = Mix(c, dark ? Color.White : Color.Black, dark ? 0.18f : 0.08f);
        l.Accent = dark ? Color.FromArgb(0x0a, 0x84, 0xff) : Color.FromArgb(0x00, 0x67, 0xc0);
        return l;
    }

    public string Key() { return Bg.ToArgb().ToString("x8"); }

    static Color Mix(Color a, Color b, float t)
    {
        return Color.FromArgb((int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t));
    }

    public static Color? FirstFill(Node n)
    {
        if (n.Kind == "Canvas")
        {
            foreach (Op op in n.Ops) { var f = op as FillOp; if (f != null) return CanvasView.Rgb(f.Color); }
            return null;
        }
        foreach (Node k in n.Kids) { Color? c = FirstFill(k); if (c.HasValue) return c; }
        return null;
    }

    /// True when the tree has a canvas that fills the window, which then needs no frame.
    public static bool Edge(Node n)
    {
        if (n.Kind == "Canvas" && (n.W <= 0 || n.H <= 0)) return true;
        foreach (Node k in n.Kids) if (Edge(k)) return true;
        return false;
    }
}

/// A text box set in a rounded, borderless pill that lights up with the accent while focused.
class FieldBox : Panel
{
    public readonly TextBox Box = new TextBox();
    readonly Look look;
    bool hot;

    public FieldBox(Look l, string fontFamily)
    {
        look = l;
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.ResizeRedraw, true);
        Height = Dpi.Px(32);
        Margin = new Padding(Dpi.Px(4), 0, Dpi.Px(8), 0);
        Anchor = AnchorStyles.Left | AnchorStyles.Right;
        Box.BorderStyle = BorderStyle.None;
        Box.Font = new Font(fontFamily, (float)(14 * Dpi.Scale), FontStyle.Regular, GraphicsUnit.Pixel);
        Box.BackColor = l.FieldBg;
        Box.ForeColor = l.Fg;
        Box.Anchor = AnchorStyles.Left | AnchorStyles.Right;
        Box.Left = Dpi.Px(12);
        Box.Width = Width - Dpi.Px(24);
        Box.Top = (Height - Box.Height) / 2;
        Box.Enter += delegate { Invalidate(); };
        Box.Leave += delegate { Invalidate(); };
        Controls.Add(Box);
        MouseEnter += delegate { hot = true; Invalidate(); };
        MouseLeave += delegate { hot = false; Invalidate(); };
        Click += delegate { Box.Focus(); };
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics;
        g.Clear(look.Bg);
        g.SmoothingMode = SmoothingMode.AntiAlias;
        Color fill = Box.Focused || !hot ? look.FieldBg : look.FieldHot;
        Box.BackColor = fill;
        var r = new RectangleF(0.5f, 0.5f, Width - 1, Height - 1);
        using (var path = Round(r, Height / 2f))
        {
            using (var b = new SolidBrush(fill)) g.FillPath(b, path);
            if (Box.Focused) using (var p = new Pen(look.Accent, 1.5f)) g.DrawPath(p, path);
            else if (!look.Dark) using (var p = new Pen(Color.FromArgb(0xd0, 0xd0, 0xd0), 1f)) g.DrawPath(p, path);
        }
    }

    static GraphicsPath Round(RectangleF r, float d)
    {
        var p = new GraphicsPath();
        p.AddArc(r.X, r.Y, d, d, 180, 90);
        p.AddArc(r.Right - d, r.Y, d, d, 270, 90);
        p.AddArc(r.Right - d, r.Bottom - d, d, d, 0, 90);
        p.AddArc(r.X, r.Bottom - d, d, d, 90, 90);
        p.CloseFigure();
        return p;
    }
}

// ---- Menus (std.app.18, std.app.50, ADR 1665) --------------------------------

/// The colours of the menu bar and its menus, taken from the app's look.
class MenuColors : ProfessionalColorTable
{
    readonly Look l;
    public MenuColors(Look look) { l = look; UseSystemColors = false; }
    public override Color MenuStripGradientBegin { get { return l.Bg; } }
    public override Color MenuStripGradientEnd { get { return l.Bg; } }
    public override Color ToolStripBorder { get { return l.Bg; } }
    public override Color ToolStripDropDownBackground { get { return l.FieldBg; } }
    public override Color ImageMarginGradientBegin { get { return l.FieldBg; } }
    public override Color ImageMarginGradientMiddle { get { return l.FieldBg; } }
    public override Color ImageMarginGradientEnd { get { return l.FieldBg; } }
    public override Color MenuItemSelected { get { return l.FieldHot; } }
    public override Color MenuItemSelectedGradientBegin { get { return l.FieldHot; } }
    public override Color MenuItemSelectedGradientEnd { get { return l.FieldHot; } }
    public override Color MenuItemPressedGradientBegin { get { return l.FieldHot; } }
    public override Color MenuItemPressedGradientMiddle { get { return l.FieldHot; } }
    public override Color MenuItemPressedGradientEnd { get { return l.FieldHot; } }
    public override Color MenuItemBorder { get { return l.FieldHot; } }
    public override Color MenuBorder { get { return l.FieldHot; } }
    public override Color SeparatorDark { get { return l.FieldHot; } }
    public override Color SeparatorLight { get { return l.FieldHot; } }
}

/// A shortcut as `run` sends it (`cmd+shift+p`); `cmd` is Control on Windows.
class Shortcut
{
    public readonly Keys Mods;
    public readonly string Key = "";
    readonly Keys code;
    readonly bool shifted; // the character itself needs Shift on this keyboard, as + does

    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern short VkKeyScanW(char c);

    public Shortcut(string s)
    {
        string[] names = { "cmd+", "ctrl+", "alt+", "shift+" };
        Keys[] masks = { Keys.Control, Keys.Control, Keys.Alt, Keys.Shift };
        for (int i = 0; i < 4; i++)
            if (s.Length > names[i].Length && s.StartsWith(names[i], StringComparison.Ordinal)) { Mods |= masks[i]; s = s.Substring(names[i].Length); }
        Key = s;
        if (s.Length == 0) return;
        for (Keys k = Keys.Back; k <= Keys.F12; k++) if (CanvasView.KeyName(k) == s) { code = k; return; }
        if (s.Length != 1) return;
        short v = VkKeyScanW(s[0]);
        if (v == -1) return;
        code = (Keys)(v & 0xff);
        shifted = (v & 0x100) != 0;
    }

    /// Whether the pressed key with its modifiers is this shortcut.
    public bool Is(Keys data)
    {
        if (code == Keys.None) return false;
        Keys k = data & Keys.KeyCode, m = data & Keys.Modifiers;
        if (k == code) return m == (shifted ? Mods | Keys.Shift : Mods);
        return m == Mods && Pad(k) == Key;
    }

    static string Pad(Keys k)
    {
        if (k >= Keys.NumPad0 && k <= Keys.NumPad9) return ((char)('0' + (k - Keys.NumPad0))).ToString();
        switch (k)
        {
            case Keys.Add: return "+";
            case Keys.Subtract: return "-";
            case Keys.Multiply: return "*";
            case Keys.Divide: return "/";
            case Keys.Decimal: return ".";
        }
        return null;
    }

    /// As Windows menus write it: `Ctrl+Shift+P`.
    public string Shown()
    {
        string n = Key.Length == 0 ? "" : char.ToUpperInvariant(Key[0]) + Key.Substring(1);
        if (Key == "pageup") n = "Page Up"; else if (Key == "pagedown") n = "Page Down"; else if (Key == "escape") n = "Esc";
        return ((Mods & Keys.Control) != 0 ? "Ctrl+" : "") + ((Mods & Keys.Alt) != 0 ? "Alt+" : "") + ((Mods & Keys.Shift) != 0 ? "Shift+" : "") + n;
    }
}

/// One entry of the menu bar that can be chosen.
class BarEntry
{
    public string Id = "";
    public Shortcut Hot;
    public bool Enabled;
}

// ---- Window --------------------------------------------------------------

/// The `view` lines waiting to be drawn (std.app.40). The reader's thread offers each one; the window's thread
/// draws the newest and skips the others, which share its `presented` event. Every line used to be queued and
/// drawn in full, so an app that sent views faster than the machine drew them built a queue without end, and
/// key presses and closing the window waited behind it.
///
/// A waiting view is drawn from a message of its own, one view a message, so the window's other messages
/// take their turn between two views. Windows hands out posted messages before the keyboard's and the
/// mouse's, so when input has waited `Patience` milliseconds behind views the next view waits for a timer,
/// which Windows hands out after input.
static class Views
{
    public sealed class Job
    {
        public string Title, Focus;
        public bool Hover, Edge, Drops, Hold, Pads;
        public List<object> Menus; // a `menus` line from before the first view
        public int W, H, LeastW, LeastH;
        public bool Full;
        public Color? Back;
        public Node Tree;
        public long Seq;
    }

    public const int Turn = 0x8000 + 0x0A11;    // WM_APP + a number of the host's own
    const double Patience = 20;
    const uint QS_INPUT = 0x0407; // keys, mouse moves and buttons, raw input

    static readonly object gate = new object();
    static Job waiting;     // the newest view not yet drawn
    static bool queued;     // a message that draws `waiting` is on its way
    static long inputSince; // when input was first seen waiting behind a view, 0 for not
    static System.Windows.Forms.Timer later;
    /// How many views were not drawn because a newer one was waiting.
    public static long Skipped;

    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, int msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetQueueStatus(uint flags);

    static double Ms(long from)
    {
        return (System.Diagnostics.Stopwatch.GetTimestamp() - from) * 1000.0 / System.Diagnostics.Stopwatch.Frequency;
    }

    /// From the reader's thread: `job` is the newest view. One that was still waiting is skipped; a menu bar
    /// that came with it is kept for this one.
    public static void Offer(HostForm form, Job job)
    {
        bool post;
        lock (gate)
        {
            if (waiting != null)
            {
                Skipped++;
                if (job.Menus == null) job.Menus = waiting.Menus;
            }
            waiting = job;
            post = !queued;
            queued = true;
        }
        if (post) form.BeginInvoke((Action)delegate { PostMessage(form.Handle, Turn, IntPtr.Zero, IntPtr.Zero); });
    }

    /// The pump took a key or mouse message: input is not waiting behind views.
    public static void InputTaken() { inputSince = 0; }

    /// On the window's thread, for `Turn`: draws the newest waiting view, then asks for another turn if
    /// one has come in the meantime.
    public static void Drain(HostForm form)
    {
        if ((GetQueueStatus(QS_INPUT) >> 16) != 0)
        {
            if (inputSince == 0) inputSince = System.Diagnostics.Stopwatch.GetTimestamp();
            else if (Ms(inputSince) >= Patience)
            {
                inputSince = 0;
                if (later == null)
                {
                    later = new System.Windows.Forms.Timer();
                    later.Interval = 1;
                    later.Tick += delegate { later.Stop(); Drain(form); };
                }
                later.Start();
                return;
            }
        }
        else inputSince = 0;
        Now(form);
        bool more;
        lock (gate)
        {
            more = waiting != null;
            if (!more) queued = false;
        }
        if (more) PostMessage(form.Handle, Turn, IntPtr.Zero, IntPtr.Zero);
    }

    /// On the window's thread: draws the waiting view, if there is one, at once. A line that needs the view
    /// before it to be shown (a surface for one of its canvases, a popup) calls this first.
    public static void Now(HostForm form)
    {
        Job job;
        lock (gate) { job = waiting; waiting = null; }
        if (job == null) return;
        if (job.Menus != null) form.ShowMenus(job.Menus);
        Backdrop.Set(job.Back);
        form.ApplySize(job.W, job.H);
        bool starts = job.Hold && !Dpi.Hold;
        Dpi.Hold = job.Hold;
        Pads.Ask(job.Pads); // std.app.59
        form.ShowView(job.Title.Length > 0 ? job.Title : HostForm.AppName.Length > 0 ? HostForm.AppName : "AIL", job.Focus, job.Tree, job.Hover, job.Edge, job.Drops);
        // std.app.58: taken when the app starts asking; a canvas that went away lets go.
        if (!job.Hold || (CanvasView.Holder != null && CanvasView.Holder.IsDisposed)) CanvasView.LetPointerGo();
        if (!job.Hold) CanvasView.Due = false;
        else if (starts) { CanvasView.Due = true; CanvasView.TakeDue(form); }
        form.SetLeast(job.LeastW, job.LeastH); form.SetFullScreen(job.Full);
        // std.app.40: paint what changed now, then tell the app which view line is on screen.
        form.Update();
        Outbox.Send("presented", "frame", job.Seq, "at", System.Diagnostics.Stopwatch.GetTimestamp() * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
    }

    /// `Now`, when the window has no canvas `id` yet: the view that makes it may still be waiting.
    public static void For(HostForm form, string id)
    {
        if (form.CanvasFor(id) == null) Now(form);
    }

    /// Tells `Views` when the pump takes keyboard or mouse input.
    public sealed class Watch : IMessageFilter
    {
        public bool PreFilterMessage(ref Message m)
        {
            if ((m.Msg >= 0x0100 && m.Msg <= 0x0109) || (m.Msg >= 0x0200 && m.Msg <= 0x020E) || (m.Msg >= 0x00A0 && m.Msg <= 0x00AD)) InputTaken();
            return false;
        }
    }
}

class HostForm : Form
{
    string shape = "";
    Node current;
    bool started;
    bool quiet; // set while the host itself changes a control
    readonly Dictionary<string, string> lastSent = new Dictionary<string, string>();
    // The texts of the edits sent for a field since the program last answered with a value it chose itself.
    readonly Dictionary<string, List<string>> edits = new Dictionary<string, List<string>>();
    readonly Dictionary<string, Control> byId = new Dictionary<string, Control>();
    readonly List<Control> leaves = new List<Control>();
    Look look = Look.From(new Node());
    Panel body; // holds the app's content with the gap around it; the menu bar docks above it
    MenuStrip strip; // the app's menu bar (std.app.50), none in edge mode
    List<object> menus = new List<object>();
    readonly List<BarEntry> barEntries = new List<BarEntry>();
    CaptionButtons caption; // only in edge mode (std.app.25, std.app.33)
    // The initial client size in points: 1000 by 720, the app's `size` (std.app.35) or AIL_APP_SIZE=WxH, which wins.
    int startW = 1000, startH = 720;
    bool sizeFromEnv, sizeSeen;
    System.Windows.Forms.Timer shotTimer; // AIL_APP_SHOT=FILE.png: the window as a PNG once the app is idle (kksimp/ail#1752)

    const int WM_NCCALCSIZE = 0x0083, WM_NCHITTEST = 0x0084, WM_NCLBUTTONDOWN = 0x00A1;
    const int HTCLIENT = 1, HTCAPTION = 2, HTTOP = 12, HTTOPLEFT = 13, HTTOPRIGHT = 14;
    const int SM_CYSIZEFRAME = 33, SM_CXPADDEDBORDER = 92;
    const int GRIP = 6; // the top edge that still resizes while the app owns the title bar
    const uint SWP_NOSIZE = 0x1, SWP_NOMOVE = 0x2, SWP_NOZORDER = 0x4, SWP_NOACTIVATE = 0x10, SWP_FRAMECHANGED = 0x20;

    [DllImport("user32.dll")] static extern int GetSystemMetrics(int index);
    [DllImport("user32.dll")] static extern bool ReleaseCapture();
    [DllImport("user32.dll")] static extern IntPtr SendMessage(IntPtr hwnd, int msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int w, int h, uint flags);

    [DllImport("dwmapi.dll")]
    static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int val, int size);

    /// AIL_APP_NAME (kksimp/ail#2334): the title until the app sends one; Main sets the taskbar identity.
    public static string AppName = "";

    public HostForm()
    {
        Deactivate += delegate { CanvasView.LetPointerGo(); }; // std.app.58
        Activated += delegate { CanvasView.TakeDue(this); };
        Text = AppName.Length > 0 ? AppName : "AIL";
        string envSize = Environment.GetEnvironmentVariable("AIL_APP_SIZE");
        int ew, eh;
        if (!string.IsNullOrEmpty(envSize) && ParseSize(envSize, out ew, out eh)) { startW = ew; startH = eh; sizeFromEnv = true; }
        else if (!string.IsNullOrEmpty(envSize)) Console.Error.WriteLine("AIL App Host: AIL_APP_SIZE must be WIDTHxHEIGHT, at least 340x240; using 1000x720");
        ClientSize = new Size(Dpi.Px(startW), Dpi.Px(startH));
        MinimumSize = new Size(Dpi.Px(340), Dpi.Px(240));
        Font = new Font(Fonts.Sans, (float)(14 * Dpi.Scale), FontStyle.Regular, GraphicsUnit.Pixel);
        FitWorkArea(Screen.PrimaryScreen, false);
        SetIcon();
        StartPosition = FormStartPosition.CenterScreen;
        BackColor = look.Bg;
        ForeColor = look.Fg;
        DragEnter += delegate (object o, DragEventArgs e)
        {
            e.Effect = e.Data.GetDataPresent(DataFormats.FileDrop) ? DragDropEffects.Copy : DragDropEffects.None;
        };
        DragDrop += delegate (object o, DragEventArgs e) { TakeFiles(e); };
    }

    /// std.app.51: one `open` per dropped file, with the canvas under the pointer and the point in it.
    void TakeFiles(DragEventArgs e)
    {
        var files = e.Data.GetData(DataFormats.FileDrop) as string[];
        if (files == null) return;
        string id = "";
        double x = 0, y = 0;
        var at = new Point(e.X, e.Y);
        foreach (CanvasView c in CanvasView.All)
        {
            if (c.IsDisposed || !c.Visible || c.FindForm() != this) continue;
            Point p = c.PointToClient(at);
            if (!c.ClientRectangle.Contains(p)) continue;
            id = c.CanvasId; x = p.X / Dpi.Scale; y = p.Y / Dpi.Scale;
        }
        foreach (string f in files) Outbox.Send("open", "id", id, "text", f, "x", x, "y", y);
        Activate();
    }

    /// `{"t":"menus"}`: the whole menu bar, each time it changes.
    public void ShowMenus(List<object> all)
    {
        menus = all;
        barEntries.Clear();
        foreach (object m in menus)
            foreach (object e in Json.Get(m, "entries") as List<object> ?? new List<object>())
            {
                string kind = Json.Text(Json.Get(e, "kind"));
                if (kind != "separator" && kind != "heading") barEntries.Add(Entry(e));
            }
        BuildStrip();
    }

    static BarEntry Entry(object e)
    {
        object en = Json.Get(e, "enabled");
        return new BarEntry { Id = Json.Text(Json.Get(e, "id")), Hot = new Shortcut(Json.Text(Json.Get(e, "key"))), Enabled = en == null || Json.Flag(en) };
    }

    /// The strip shows outside edge mode while the app has menus; the shortcuts work either way.
    void BuildStrip()
    {
        if (strip != null)
        {
            Controls.Remove(strip);
            strip.Dispose();
            strip = null;
            MainMenuStrip = null;
        }
        if (menus.Count == 0 || EdgeMode.On) return;
        var paint = new ToolStripProfessionalRenderer(new MenuColors(look)) { RoundedEdges = false };
        var s = new MenuStrip { Font = Font, BackColor = look.Bg, ForeColor = look.Fg, Renderer = paint, Dock = DockStyle.Top };
        foreach (object m in menus)
        {
            var top = new ToolStripMenuItem(Json.Text(Json.Get(m, "title")).Replace("&", "&&")) { ForeColor = look.Fg };
            top.DropDown.Font = Font;
            top.DropDown.BackColor = look.FieldBg;
            top.DropDown.Renderer = paint;
            foreach (object e in Json.Get(m, "entries") as List<object> ?? new List<object>())
            {
                BarEntry b = Entry(e);
                top.DropDownItems.Add(EntryItem(e, delegate { Choose(b); }));
            }
            s.Items.Add(top);
        }
        strip = s;
        Controls.Add(s); // added last, so it docks first and the body fills the rest
        MainMenuStrip = s;
    }

    /// One entry of a menu: a separator, a heading, or an item that calls `chosen`.
    ToolStripItem EntryItem(object e, Action chosen)
    {
        string kind = Json.Text(Json.Get(e, "kind")), label = Json.Text(Json.Get(e, "label")).Replace("&", "&&");
        if (kind == "separator") return new ToolStripSeparator();
        if (kind == "heading") return new ToolStripMenuItem(label) { Enabled = false, Font = new Font(Font, FontStyle.Bold), ForeColor = look.Fg };
        BarEntry b = Entry(e);
        var item = new ToolStripMenuItem(label) { Checked = Json.Flag(Json.Get(e, "checked")), Enabled = b.Enabled, ForeColor = look.Fg };
        if (b.Hot.Key.Length > 0) item.ShortcutKeyDisplayString = b.Hot.Shown();
        item.Click += delegate { chosen(); };
        return item;
    }

    /// While a text box has the focus, the shortcuts of Cut, Copy, Paste and Select All act on it.
    void Choose(BarEntry b)
    {
        var box = ActiveControl as TextBox;
        if (box != null && b.Hot.Mods == Keys.Control)
        {
            switch (b.Hot.Key)
            {
                case "x": box.Cut(); return;
                case "c": box.Copy(); return;
                case "v": box.Paste(); return;
                case "a": box.SelectAll(); return;
            }
        }
        Outbox.Send("popup", "id", "menubar", "text", b.Id);
    }

    /// The form sees a key before the focused control, so a menu's shortcut never also arrives as `key`.
    protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
    {
        foreach (BarEntry b in barEntries)
        {
            if (!b.Enabled || !b.Hot.Is(keyData)) continue;
            Choose(b);
            return true;
        }
        return base.ProcessCmdKey(ref msg, keyData);
    }

    static bool ParseSize(string t, out int w, out int h)
    {
        w = 0; h = 0;
        string[] p = t.Split('x');
        return p.Length == 2 && int.TryParse(p[0], out w) && int.TryParse(p[1], out h) && w >= 340 && h >= 240 && w <= 16384 && h <= 16384;
    }

    int leastW, leastH;
    bool full;
    FormBorderStyle borderWas;
    Rectangle boundsWas;
    FormWindowState stateWas;

    /// std.app.55: the smallest the window can be made, never more than the screen has room for.
    public void SetLeast(int w, int h)
    {
        if (w == leastW && h == leastH) return;
        leastW = w; leastH = h;
        ApplyLeast();
    }

    void ApplyLeast()
    {
        Size floor = new Size(Dpi.Px(340), Dpi.Px(240));
        if (leastW <= 0 && leastH <= 0) { MinimumSize = floor; return; }
        Size outer = SizeFromClientSize(new Size(Dpi.Px(leastW), Dpi.Px(leastH)));
        Rectangle wa = (IsHandleCreated ? Screen.FromHandle(Handle) : Screen.PrimaryScreen).WorkingArea;
        MinimumSize = new Size(Math.Max(floor.Width, Math.Min(outer.Width, wa.Width)),
                               Math.Max(floor.Height, Math.Min(outer.Height, wa.Height)));
    }

    /// std.app.56: a borderless window over the whole monitor. Acted on when the app's wish changes.
    public void SetFullScreen(bool on)
    {
        if (on == full) return;
        full = on;
        if (on)
        {
            stateWas = WindowState;
            WindowState = FormWindowState.Normal;
            boundsWas = Bounds;
            borderWas = FormBorderStyle;
            FormBorderStyle = FormBorderStyle.None;
            Bounds = Screen.FromHandle(Handle).Bounds;
        }
        else
        {
            FormBorderStyle = borderWas;
            Bounds = boundsWas;
            WindowState = stateWas;
        }
    }

    /// std.app.35: the size the app asks for on its first `view` line, unless AIL_APP_SIZE was set.
    public void ApplySize(int w, int h)
    {
        if (sizeSeen || full) return;
        sizeSeen = true;
        if (sizeFromEnv || w < 340 || h < 240 || w > 16384 || h > 16384) return;
        startW = w; startH = h;
        ClientSize = new Size(Dpi.Px(w), Dpi.Px(h));
        FitWorkArea(IsHandleCreated ? Screen.FromHandle(Handle) : Screen.PrimaryScreen, true);
    }

    /// kksimp/ail#2304: the first size fits the monitor's work area (the screen less the taskbar), and the
    /// window is centred in it again, so it never opens partly off screen or under the taskbar.
    void FitWorkArea(Screen scr, bool centre)
    {
        Rectangle wa = scr.WorkingArea;
        int w = Math.Min(Width, wa.Width), h = Math.Min(Height, wa.Height);
        if (w == Width && h == Height && !centre) return;
        if (w != Width || h != Height) Size = new Size(w, h);
        if (centre && IsHandleCreated && WindowState == FormWindowState.Normal)
            Location = new Point(wa.Left + (wa.Width - Width) / 2, wa.Top + (wa.Height - Height) / 2);
    }

    /// Re-arms the idle timer; when it fires the window is written to AIL_APP_SHOT.
    void ShotArm()
    {
        string path = Environment.GetEnvironmentVariable("AIL_APP_SHOT");
        if (string.IsNullOrEmpty(path)) return;
        if (shotTimer == null)
        {
            shotTimer = new System.Windows.Forms.Timer { Interval = 400 };
            shotTimer.Tick += delegate { ShotNow(path); };
        }
        shotTimer.Stop();
        shotTimer.Start();
    }

    void ShotNow(string path)
    {
        shotTimer.Stop();
        bool ok = false;
        try
        {
            // The client area only, as the macOS and Linux hosts write (kksimp/ail#2237): the window rectangle
            // also holds the title bar and the invisible resize border (about 8 px left, right and below).
            using (var bmp = new Bitmap(Width, Height))
            {
                DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
                Point at = PointToScreen(Point.Empty);
                var area = Rectangle.Intersect(
                    new Rectangle(at.X - Bounds.X, at.Y - Bounds.Y, ClientSize.Width, ClientSize.Height),
                    new Rectangle(0, 0, Width, Height));
                if (area.Width <= 0 || area.Height <= 0) area = new Rectangle(0, 0, Width, Height);
                using (var client = bmp.Clone(area, bmp.PixelFormat)) client.Save(path, ImageFormat.Png);
                ok = true;
            }
        }
        catch (Exception ex) { Console.Error.WriteLine("AIL App Host: cannot write " + path + ": " + ex.Message); }
        if (!ok || Environment.GetEnvironmentVariable("AIL_APP_SHOT_EXIT") == "1") Application.Exit();
    }

    /// AIL_APP_ICON names a PNG for the window and the taskbar.
    void SetIcon()
    {
        string path = Environment.GetEnvironmentVariable("AIL_APP_ICON");
        if (string.IsNullOrEmpty(path) || !File.Exists(path)) return;
        try { using (var bmp = new Bitmap(path)) Icon = Icon.FromHandle(bmp.GetHicon()); }
        catch (Exception) { }
    }

    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        double before = Dpi.Scale;
        Dpi.Refresh(Handle);
        if (Math.Abs(Dpi.Scale - before) > 0.001)
        {
            // The window is on a monitor with another scale than the primary one.
            ClientSize = new Size(Dpi.Px(startW), Dpi.Px(startH));
            ApplyLeast();
            Font = new Font(Fonts.Sans, (float)(14 * Dpi.Scale), FontStyle.Regular, GraphicsUnit.Pixel);
        }
        Chrome();
    }

    // WM_DPICHANGED: take the suggested rectangle, rebuild at the new scale, report the new sizes.
    protected override void WndProc(ref Message m)
    {
        if (m.Msg == Views.Turn) { Views.Drain(this); return; }
        if (m.Msg == 0x02E0)
        {
            Dpi.Refresh(Handle);
            var r = (RECT)Marshal.PtrToStructure(m.LParam, typeof(RECT));
            SetBounds(r.L, r.T, r.R - r.L, r.B - r.T);
            ApplyLeast();
            Font = new Font(Fonts.Sans, (float)(14 * Dpi.Scale), FontStyle.Regular, GraphicsUnit.Pixel);
            if (current != null)
            {
                shape = ""; // rebuild the controls at the new scale
                ShowView(Text, "", current, Dpi.Hover, EdgeMode.On, AllowDrop);
            }
            foreach (Control c in byId.Values)
            {
                var cv = c as CanvasView;
                if (cv != null) { cv.ReportAgain(); cv.Invalidate(); }
            }
            return;
        }
        EdgeProc(ref m);
    }

    [StructLayout(LayoutKind.Sequential)]
    struct RECT { public int L, T, R, B; }

    /// Dark or light title bar in the window's own color (Windows 10 1809+ and 11; ignored elsewhere).
    void Chrome()
    {
        if (!IsHandleCreated) return;
        try
        {
            int dark = look.Dark ? 1 : 0;
            if (DwmSetWindowAttribute(Handle, 20, ref dark, 4) != 0) DwmSetWindowAttribute(Handle, 19, ref dark, 4);
            int cap = look.Bg.R | (look.Bg.G << 8) | (look.Bg.B << 16);
            int txt = look.Fg.R | (look.Fg.G << 8) | (look.Fg.B << 16);
            DwmSetWindowAttribute(Handle, 35, ref cap, 4);  // DWMWA_CAPTION_COLOR
            DwmSetWindowAttribute(Handle, 34, ref cap, 4);  // DWMWA_BORDER_COLOR
            DwmSetWindowAttribute(Handle, 36, ref txt, 4);  // DWMWA_TEXT_COLOR
            int round = 2;                                  // DWMWCP_ROUND: Windows 11 corners in edge mode too (kksimp/ail#2304)
            DwmSetWindowAttribute(Handle, 33, ref round, 4); // DWMWA_WINDOW_CORNER_PREFERENCE; ignored before Windows 11
        }
        catch (DllNotFoundException) { }
        catch (EntryPointNotFoundException) { }
    }

    /// Edge mode keeps the frame (shadow, snapping, resize edges, rounded corners) but gives the client
    /// area the title bar's room: WM_NCCALCSIZE leaves the top at the window's top.
    void EdgeProc(ref Message m)
    {
        if (EdgeMode.On && m.Msg == WM_NCCALCSIZE && m.WParam != IntPtr.Zero)
        {
            int top = Marshal.ReadInt32(m.LParam, 4); // rgrc[0].top: left, top, right, bottom
            base.WndProc(ref m);
            int inset = WindowState == FormWindowState.Maximized ? GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER) : 0;
            Marshal.WriteInt32(m.LParam, 4, top + inset);
            return;
        }
        base.WndProc(ref m);
        if (EdgeMode.On && m.Msg == WM_NCHITTEST && (int)m.Result == HTCLIENT && WindowState == FormWindowState.Normal && !full)
        {
            long l = m.LParam.ToInt64();
            Point p = PointToClient(new Point((short)(l & 0xffff), (short)((l >> 16) & 0xffff)));
            if (p.Y >= 0 && p.Y < GRIP)
            {
                int right = ClientSize.Width - (caption != null ? caption.Width : 0);
                if (p.X < GRIP) m.Result = (IntPtr)HTTOPLEFT;
                else if (p.X >= ClientSize.Width - GRIP) m.Result = (IntPtr)HTTOPRIGHT;
                else if (p.X < right) m.Result = (IntPtr)HTTOP; // the buttons keep their top rows
            }
        }
    }

    protected override void OnResize(EventArgs e)
    {
        base.OnResize(e);
        if (caption != null) caption.Invalidate(); // maximise or restore glyph
    }

    void SetEdge(bool on)
    {
        if (EdgeMode.On == on) return;
        EdgeMode.On = on;
        // Make Windows ask for the client area again, with or without the title bar.
        if (IsHandleCreated)
            SetWindowPos(Handle, IntPtr.Zero, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    /// `{"t":"drag"}` (std.app.25): the press in the app's strip moves the window, as a title bar would.
    public void BeginDrag()
    {
        CanvasView held = CanvasView.Held;
        if (held != null && (Control.MouseButtons & MouseButtons.Left) != 0)
        {
            ReleaseCapture();
            SendMessage(Handle, WM_NCLBUTTONDOWN, (IntPtr)HTCAPTION, IntPtr.Zero);
        }
        if (held != null) held.ReleaseHeld();
    }

    /// `{"t":"zoom"}`: maximise, or restore.
    public void Zoom()
    {
        WindowState = WindowState == FormWindowState.Maximized ? FormWindowState.Normal : FormWindowState.Maximized;
    }

    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        base.OnFormClosing(e);
        Outbox.Send("close");
    }

    // std.app.30 (ADR 1008): "dark" or "light" from the apps theme setting, once after `start`
    // and on every change.
    string appearance = "";

    static string SystemAppearance()
    {
        try
        {
            object v = Microsoft.Win32.Registry.GetValue(
                @"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "AppsUseLightTheme", 1);
            if (v is int && (int)v == 0) return "dark";
        }
        catch (Exception) { }
        return "light";
    }

    void SendAppearance()
    {
        string now = SystemAppearance();
        if (now == appearance) return;
        appearance = now;
        Outbox.Send("appearance", "text", now);
    }

    public void ShowView(string title, string focus, Node tree, bool hover, bool edge, bool drops)
    {
        Dpi.Hover = hover;
        if (AllowDrop != drops) AllowDrop = drops;
        Text = title;
        ShotArm();
        SetEdge(edge && Look.Edge(tree));
        Look next = Look.From(tree);
        string s = tree.Shape() + "|" + next.Key() + (EdgeMode.On ? "|edge" : "");
        string wantFocus = focus;
        // The first line to the program is `start`, ahead of any `resize` the layout causes.
        if (!started)
        {
            started = true;
            Outbox.Send("start", EdgeMode.Cat(new object[] { "screen_w", ScreenInfo.W, "screen_h", ScreenInfo.H, "scale", Dpi.Scale, "sans_line", Fonts.SansLine(), "notify", true }, EdgeMode.Insets()));
            SendAppearance();
            Microsoft.Win32.SystemEvents.UserPreferenceChanged += delegate { SendAppearance(); };
        }
        if (s != shape)
        {
            string keep = ActiveControl != null && ActiveControl.Tag is string ? (string)ActiveControl.Tag : "";
            if (wantFocus.Length == 0) wantFocus = keep;
            SuspendLayout();
            look = next;
            BackColor = look.Bg;
            ForeColor = look.Fg;
            Chrome();
            // std.gfx3d.10: a program draws into a 3D view's child window, so it outlives its canvas.
            foreach (var pair in byId)
            {
                var had = pair.Value as CanvasView;
                if (had == null || had.Gpu == null) continue;
                had.Controls.Remove(had.Gpu);
                aside[pair.Key] = had.Gpu;
                had.Gpu = null;
            }
            var old = new Control[Controls.Count];
            Controls.CopyTo(old, 0);
            Controls.Clear();
            foreach (Control o in old) o.Dispose();
            byId.Clear();
            leaves.Clear();
            Control root = Build(tree, true);
            root.Dock = DockStyle.Fill;
            body = new Panel { Dock = DockStyle.Fill, BackColor = look.Bg, ForeColor = look.Fg, Padding = new Padding(Look.Edge(tree) ? 0 : Dpi.Px(8)) };
            body.Controls.Add(root);
            Controls.Add(body);
            strip = null; // disposed with the others
            MainMenuStrip = null;
            BuildStrip();
            caption = null;
            CaptionButtons.Current = null;
            if (EdgeMode.On)
            {
                caption = new CaptionButtons(this, look);
                CaptionButtons.Current = caption;
                caption.Location = new Point(ClientSize.Width - caption.Width, 0);
                Controls.Add(caption);
                caption.BringToFront();
            }
            ResumeLayout(true);
            shape = s;
            foreach (string id in new List<string>(aside.Keys))
            {
                CanvasView now = CanvasById(id);
                if (now == null) continue; // hidden until a later tree has it again
                GpuWindow g = aside[id];
                aside.Remove(id);
                now.Gpu = g;
                now.Controls.Add(g);
                g.Stale = true;
                if (g.Owed) { g.Owed = false; GpuWindow.Presented(now, id); }
            }
        }
        current = tree;
        int idx = 0;
        quiet = true;
        Apply(tree, ref idx);
        quiet = false;
        if (wantFocus.Length > 0)
        {
            Control c;
            if (byId.TryGetValue(wantFocus, out c) && !c.Focused) c.Focus();
        }
    }

    /// The 3D views whose canvas is not in the tree.
    readonly Dictionary<string, GpuWindow> aside = new Dictionary<string, GpuWindow>();

    /// Frees a 3D view's child window wherever it is.
    public void DropGpu(string id)
    {
        GpuWindow.Remove(CanvasById(id));
        GpuWindow g;
        if (aside.TryGetValue(id, out g)) { aside.Remove(id); g.Free(); }
    }

    public void PresentedGpu(string id)
    {
        GpuWindow g;
        if (aside.TryGetValue(id, out g)) g.Owed = true;
        else GpuWindow.Presented(CanvasById(id), id);
    }

    public CanvasView CanvasFor(string id) { return CanvasById(id); }

    CanvasView CanvasById(string id)
    {
        Control c;
        return byId.TryGetValue(id, out c) ? c as CanvasView : null;
    }

    /// std.app.18: the app's menu at (x, y) of canvas `id`, answered with a `popup` event whose `text` is
    /// the chosen label, empty if dismissed (or if the canvas does not exist).
    public void ShowPopup(string id, double x, double y, List<object> items, List<object> entries)
    {
        CanvasView v = CanvasById(id);
        if (v == null) { Outbox.Send("popup", "id", id, "text", ""); return; }
        var menu = new ContextMenuStrip { Font = Font, BackColor = look.FieldBg, ForeColor = look.Fg };
        string chosen = "";
        if (entries.Count == 0)
        {
            foreach (object o in items)
            {
                string label = o as string ?? "";
                var mi = new ToolStripMenuItem(label);
                mi.Click += delegate { chosen = label; };
                menu.Items.Add(mi);
            }
        }
        // std.app.18: entries with separators, headings, check marks and disabled items; the answer is the id.
        foreach (object e in entries)
        {
            string eid = Json.Text(Json.Get(e, "id"));
            menu.Items.Add(EntryItem(e, delegate { chosen = eid; }));
        }
        // `Closed` can come before the item's click; answer once both have run.
        menu.Closed += delegate
        {
            BeginInvoke((Action)delegate { Outbox.Send("popup", "id", id, "text", chosen); menu.Dispose(); });
        };
        menu.Show(v, new Point(Dpi.Px(x), Dpi.Px(y)));
    }

    /// std.app.22: a native chooser for a folder or a file, answered with `picked` (`text` empty if cancelled).
    public void ShowPick(string id, string prompt, bool folders, string start, string[] types)
    {
        string path = "";
        try
        {
            if (folders)
            {
                using (var d = new FolderBrowserDialog())
                {
                    d.Description = prompt;
                    if (start.Length > 0 && Directory.Exists(start)) d.SelectedPath = start;
                    if (d.ShowDialog(this) == DialogResult.OK) path = d.SelectedPath;
                }
            }
            else
            {
                using (var d = new OpenFileDialog())
                {
                    d.Title = prompt;
                    if (start.Length > 0 && Directory.Exists(start)) d.InitialDirectory = start;
                    // `types` (ADR 1625): only files with these extensions.
                    if (types.Length > 0)
                    {
                        string pat = string.Join(";", Array.ConvertAll(types, t => "*." + t));
                        d.Filter = pat + "|" + pat;
                    }
                    if (d.ShowDialog(this) == DialogResult.OK) path = d.FileName;
                }
            }
        }
        catch (Exception)
        {
            Outbox.Send("pick_error", "id", id, "text", "the file chooser failed");
            return;
        }
        Outbox.Send("picked", "id", id, "text", path);
    }

    /// std.gfx.6: the canvas of a shared surface takes the keyboard, and the window is sized so the
    /// canvas is exactly the surface, one point per pixel.
    /// A 3D view asks with `fit`/`focus` false that the window keep its size and the keyboard stay (std.gfx3d.35, .36).
    public void FitSurface(string id, int w, int h, bool fit, bool focus)
    {
        CanvasView v = CanvasById(id);
        if (v == null) return;
        if (focus) v.Focus();
        if (!fit || full) { v.Invalidate(); return; }
        int dx = Dpi.Px(w) - v.Width, dy = Dpi.Px(h) - v.Height;
        // A canvas that is the whole view (a std.gfx program) has a fixed size, so the window is
        // measured by the panel holding it. AIL_APP_SIZE wins.
        bool alone = current != null && current.Kind == "Canvas" && !sizeFromEnv;
        if (alone)
        {
            dx = Dpi.Px(w) + body.Padding.Horizontal - body.Width;
            dy = Dpi.Px(h) + body.Padding.Vertical - body.Height;
        }
        if (dx != 0 || dy != 0)
        {
            ClientSize = new Size(ClientSize.Width + dx, ClientSize.Height + dy);
            if (alone) FitWorkArea(Screen.FromHandle(Handle), true);
        }
        v.Invalidate();
    }

    /// Pushes the new values into the controls of an unchanged shape, in tree order.
    void Apply(Node n, ref int idx)
    {
        switch (n.Kind)
        {
            case "Label": leaves[idx++].Text = n.Text; break;
            case "Field":
                var tb = (TextBox)leaves[idx++];
                string last;
                // A view that echoes an edit sent before the newest one is out of date: typing has gone on
                // since, so it must not overwrite the box. One that echoes the newest edit is in step. Any
                // other value is the program's own choice and wins.
                List<string> es;
                if (edits.TryGetValue(n.Id, out es) && es.Count > 0)
                {
                    int at = es.LastIndexOf(n.Text);
                    if (at >= 0)
                    {
                        if (at == es.Count - 1) { es.Clear(); lastSent[n.Id] = n.Text; }
                        else es.RemoveRange(0, at + 1);
                        break;
                    }
                    es.Clear();
                }
                // The user's typing stands until the program sends a different value than last time.
                if (!lastSent.TryGetValue(n.Id, out last) || last != n.Text)
                {
                    lastSent[n.Id] = n.Text;
                    if (tb.Text != n.Text) { tb.Text = n.Text; tb.SelectionStart = tb.Text.Length; }
                }
                break;
            case "Toggle": ((CheckBox)leaves[idx++]).Checked = n.On; break;
            case "Button": idx++; break;
            case "Canvas":
                var cv = (CanvasView)leaves[idx++];
                cv.Ops = n.Ops;
                if (cv.Gpu != null) { cv.Gpu.Stale = true; GpuWindow.Due(cv, n.Id); }
                cv.Invalidate();
                cv.RecheckPointer();
                cv.PlaceIme();
                break;
            case "Spacer": break;
            default: foreach (Node k in n.Kids) Apply(k, ref idx); break;
        }
    }

    /// True when a node wants the leftover space along an axis.
    static bool Grows(Node n, bool vertical)
    {
        if (n.Kind == "Spacer") return true;
        if (n.Kind == "Canvas") return vertical ? n.H <= 0 : n.W <= 0;
        if (n.Kind == "Field") return !vertical;
        foreach (Node k in n.Kids)
            if (Grows(k, vertical)) return true;
        return false;
    }

    Control Build(Node n, bool root = false, bool parentVertical = true)
    {
        switch (n.Kind)
        {
            case "Label":
                var l = new Label { Text = n.Text, AutoSize = true, Margin = new Padding(8, 6, 8, 6), ForeColor = look.Fg, BackColor = look.Bg };
                leaves.Add(l);
                return l;
            case "Button":
                var b = new Button
                {
                    Text = n.Text, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Tag = n.Id, Margin = new Padding(4, 3, 4, 3),
                    Padding = new Padding(10, 3, 10, 3), FlatStyle = FlatStyle.Flat, UseVisualStyleBackColor = false,
                    BackColor = look.FieldBg, ForeColor = look.Fg, Cursor = Cursors.Hand
                };
                b.FlatAppearance.BorderSize = look.Dark ? 0 : 1;
                b.FlatAppearance.BorderColor = Color.FromArgb(0xd0, 0xd0, 0xd0);
                b.FlatAppearance.MouseOverBackColor = look.FieldHot;
                b.FlatAppearance.MouseDownBackColor = look.Accent;
                string bid = n.Id;
                b.Click += delegate { Outbox.Send("press", "id", bid); };
                byId[n.Id] = b;
                leaves.Add(b);
                return b;
            case "Field":
                var box = new FieldBox(look, Fonts.Sans) { MinimumSize = new Size(120, 0) };
                var t = box.Box;
                t.Tag = n.Id;
                string fid = n.Id;
                t.TextChanged += delegate
                {
                    if (quiet) return;
                    lastSent[fid] = null;
                    List<string> es;
                    if (!edits.TryGetValue(fid, out es)) { es = new List<string>(); edits[fid] = es; }
                    if (es.Count >= 256) es.RemoveAt(0);
                    es.Add(t.Text);
                    Outbox.Send("edit", "id", fid, "text", t.Text);
                };
                t.KeyDown += delegate (object s, KeyEventArgs e)
                {
                    if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; Outbox.Send("submit", "id", fid); }
                };
                SetHint(t, n.Hint);
                byId[n.Id] = t;
                leaves.Add(t);
                return box;
            case "Toggle":
                var c = new CheckBox { Text = n.Text, AutoSize = true, Checked = n.On, Tag = n.Id, Margin = new Padding(8, 6, 8, 6), ForeColor = look.Fg, BackColor = look.Bg };
                string tid = n.Id;
                c.CheckedChanged += delegate { if (!quiet) Outbox.Send("toggle", "id", tid, "text", c.Checked ? "on" : "off"); };
                byId[n.Id] = c;
                leaves.Add(c);
                return c;
            case "Canvas":
                var cv = new CanvasView { CanvasId = n.Id, Tag = n.Id, Ops = n.Ops, Margin = new Padding(0) };
                Color? first = Look.FirstFill(n);
                cv.BackColor = first.HasValue ? first.Value : look.Bg;
                if (n.W > 0) cv.Width = Dpi.Px(n.W);
                if (n.H > 0) cv.Height = Dpi.Px(n.H);
                cv.Dock = n.W > 0 && n.H > 0 ? DockStyle.None : DockStyle.Fill;
                byId[n.Id] = cv;
                leaves.Add(cv);
                return cv;
            case "Spacer":
                return new Panel { Margin = new Padding(0), Size = new Size(1, 1), Dock = DockStyle.Fill };
            default:
                return BuildBox(n, root, parentVertical);
        }
    }

    Control BuildBox(Node n, bool root, bool parentVertical)
    {
        // A box whose canvases are painted in one colour is a surface of that colour (a toolbar under a darker tab strip).
        Look outer = look;
        Color? surface = root ? null : Look.FirstFill(n);
        if (surface.HasValue) look = Look.Over(surface.Value);
        try { return BuildBoxIn(n, root, parentVertical); }
        finally { look = outer; }
    }

    Control BuildBoxIn(Node n, bool root, bool parentVertical)
    {
        bool vertical = n.Kind == "Column";
        // The window's own box fills it; a nested box takes its content's size unless it grows.
        bool auto = !root && !Grows(n, parentVertical);
        var t = new TableLayoutPanel { Margin = new Padding(0), Padding = new Padding(0), AutoSize = auto, Dock = DockStyle.Fill, BackColor = look.Bg };
        t.GrowStyle = TableLayoutPanelGrowStyle.FixedSize;
        int count = n.Kids.Count;
        if (vertical) { t.ColumnCount = 1; t.RowCount = count; t.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 100)); }
        else { t.RowCount = 1; t.ColumnCount = count; t.RowStyles.Add(new RowStyle(SizeType.Percent, 100)); }
        int grow = 0;
        foreach (Node k in n.Kids) if (Grows(k, vertical)) grow++;
        for (int i = 0; i < count; i++)
        {
            Node k = n.Kids[i];
            Control c = Build(k, false, vertical);
            bool g = Grows(k, vertical);
            SizeType st = g ? SizeType.Percent : SizeType.AutoSize;
            float amount = g ? 100f / grow : 0;
            if (vertical) t.RowStyles.Add(new RowStyle(st, amount)); else t.ColumnStyles.Add(new ColumnStyle(st, amount));
            if (vertical && !(c is CanvasView && c.Dock == DockStyle.None) && !(c is Button) && !(c is CheckBox))
                c.Dock = c.Dock == DockStyle.Fill ? DockStyle.Fill : DockStyle.Top;
            t.Controls.Add(c, vertical ? 0 : i, vertical ? i : 0);
        }
        return t;
    }

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern IntPtr SendMessage(IntPtr h, int msg, IntPtr w, string l);

    static void SetHint(TextBox t, string hint)
    {
        if (hint.Length == 0) return;
        EventHandler apply = delegate { SendMessage(t.Handle, 0x1501, (IntPtr)1, hint); }; // EM_SETCUEBANNER
        if (t.IsHandleCreated) apply(null, null);
        else t.HandleCreated += apply;
    }
}

// ---- Entry ---------------------------------------------------------------

static class Program
{
    /// std.app.13: the advance width of each requested run, in the font a `Str` op of the
    /// same family, size and weight is drawn in, answered as one `measured` event.
    static void AnswerMeasure(List<object> runs)
    {
        var widths = new List<string>();
        var fonts = new List<string>();
        using (var bmp = new Bitmap(1, 1))
        using (var g = Graphics.FromImage(bmp))
        {
            TextMode.Apply(g);
            // A run that ends in a space (the text before a bold or linked word) must count it.
            foreach (object r in runs)
            {
                string font = Json.Text(Json.Get(r, "font"));
                Font f = Fonts.Get(font, Json.Num(Json.Get(r, "size")),
                                   Json.Flag(Json.Get(r, "bold")), Json.Flag(Json.Get(r, "italic")), false);
                float w = TextMode.Width(g, Json.Text(Json.Get(r, "text")), f);
                widths.Add(w.ToString("0.000", CultureInfo.InvariantCulture));
                fonts.Add(Fonts.Resolve(font).Replace(',', ' '));
            }
        }
        // std.app.28: the family each run was measured in.
        Outbox.Send("measured", "text", string.Join(",", widths.ToArray()), "fonts", string.Join(",", fonts.ToArray()));
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    static extern int SetCurrentProcessExplicitAppUserModelID(string id);

    /// kksimp/ail#2334: AIL_APP_NAME gives the app its own taskbar group (an AppUserModelID made from the
    /// name), apart from other apps on this host, and its title until the app sends one.
    static void NameApp()
    {
        string name = Environment.GetEnvironmentVariable("AIL_APP_NAME");
        if (string.IsNullOrEmpty(name)) return;
        HostForm.AppName = name;
        var id = new StringBuilder("Voltare.AIL.");
        foreach (char c in name) if (c < 128 && char.IsLetterOrDigit(c)) id.Append(c);
        if (id.Length == 12) id.Append("App");
        try { SetCurrentProcessExplicitAppUserModelID(id.ToString().Length > 128 ? id.ToString().Substring(0, 128) : id.ToString()); }
        catch (EntryPointNotFoundException) { }
        catch (DllNotFoundException) { }
    }

    [STAThread]
    static void Main()
    {
        NameApp();
        Dpi.Aware();
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        var form = new HostForm();
        Application.AddMessageFilter(new Views.Watch());
        var reader = new Thread(delegate ()
        {
            var input = new StreamReader(Console.OpenStandardInput(), new UTF8Encoding(false));
            bool first = true;
            long viewSeq = 0;
            List<object> firstMenus = null; // a `menus` line before the first view waits for it
            string line;
            while ((line = input.ReadLine()) != null)
            {
                object obj = Json.Parse(line);
                string kind = Json.Text(Json.Get(obj, "t"));
                if (kind == "pick")
                {
                    string pid = Json.Text(Json.Get(obj, "id")), prompt = Json.Text(Json.Get(obj, "prompt")), pstart = Json.Text(Json.Get(obj, "start"));
                    bool folders = Json.Flag(Json.Get(obj, "folders"));
                    var ptypes = new List<string>();
                    var tarr = Json.Get(obj, "types") as List<object>;
                    if (tarr != null) foreach (object t in tarr) { string s = Json.Text(t); if (s.Length > 0) ptypes.Add(s); }
                    string[] pt = ptypes.ToArray();
                    form.BeginInvoke((Action)delegate { Views.Now(form); form.ShowPick(pid, prompt, folders, pstart, pt); });
                    continue;
                }
                if (kind == "menus")
                {
                    List<object> menus = Json.Get(obj, "menus") as List<object> ?? new List<object>();
                    if (first) firstMenus = menus;
                    else form.BeginInvoke((Action)delegate { Views.Now(form); form.ShowMenus(menus); });
                    continue;
                }
                if (kind == "popup")
                {
                    string uid = Json.Text(Json.Get(obj, "id"));
                    double ux = Json.Num(Json.Get(obj, "x")), uy = Json.Num(Json.Get(obj, "y"));
                    List<object> items = Json.Get(obj, "items") as List<object> ?? new List<object>();
                    List<object> entries = Json.Get(obj, "entries") as List<object> ?? new List<object>();
                    form.BeginInvoke((Action)delegate { Views.Now(form); form.ShowPopup(uid, ux, uy, items, entries); });
                    continue;
                }
                if (kind == "surface")
                {
                    string sid = Json.Text(Json.Get(obj, "id"));
                    int sw = (int)Json.Num(Json.Get(obj, "w")), sh = (int)Json.Num(Json.Get(obj, "h"));
                    bool sfit = !false.Equals(Json.Get(obj, "fit")), sfocus = !false.Equals(Json.Get(obj, "focus"));
                    Mapped was = Surfaces.Get(sid); // unmapped on the form's thread, where it may be being drawn
                    if (Surfaces.Attach(obj)) form.BeginInvoke((Action)delegate { Views.Now(form); Surfaces.Remove(sid, was); form.DropGpu(sid); form.FitSurface(sid, sw, sh, sfit, sfocus); });
                    else Console.Error.WriteLine("AIL App Host: cannot map the surface");
                    continue;
                }
                if (kind == "gpuwin")
                {
                    object win = obj;
                    string gid = Json.Text(Json.Get(obj, "id"));
                    int gw = (int)Json.Num(Json.Get(obj, "w")), gh = (int)Json.Num(Json.Get(obj, "h"));
                    bool gfit = !false.Equals(Json.Get(obj, "fit")), gfocus = !false.Equals(Json.Get(obj, "focus"));
                    form.BeginInvoke((Action)delegate { Views.Now(form); form.FitSurface(gid, gw, gh, gfit, gfocus); GpuWindow.Attach(form.CanvasFor(gid), win); });
                    continue;
                }
                if (kind == "viewoff")
                {
                    // std.gfx3d.35, std.gfx3d.37: take away what lies under the canvas's ops, on the form's thread, where it is drawn.
                    // With "keep" the view comes back at another size: its picture stays until the lines that follow
                    // replace it (ADR 1902).
                    if (Json.Flag(Json.Get(obj, "keep"))) continue;
                    string oid = Json.Text(Json.Get(obj, "id"));
                    Mapped old = Surfaces.Get(oid); // a `surface` line read before the form gets here has made a new one
                    form.BeginInvoke((Action)delegate
                    {
                        Views.Now(form);
                        CanvasView c = form.CanvasFor(oid);
                        form.DropGpu(oid);
                        Surfaces.Remove(oid, old);
                        if (c != null) c.Invalidate();
                    });
                    continue;
                }
                if (kind == "gpuask")
                {
                    string aid = Json.Text(Json.Get(obj, "id"));
                    int stamp = (int)Json.Num(Json.Get(obj, "stamp"));
                    form.BeginInvoke((Action)delegate { Views.For(form, aid); GpuWindow.Asked(form.CanvasFor(aid), aid, stamp); });
                    continue;
                }
                if (kind == "gpupresented")
                {
                    string pid = Json.Text(Json.Get(obj, "id"));
                    form.BeginInvoke((Action)delegate { Views.For(form, pid); form.PresentedGpu(pid); });
                    continue;
                }
                if (kind == "text")
                {
                    string tid = Json.Text(Json.Get(obj, "id"));
                    Surfaces.SetText(tid, Json.Get(obj, "items") as List<object>);
                    continue;
                }
                if (kind == "present")
                {
                    string qid = Json.Text(Json.Get(obj, "id"));
                    Surfaces.Present(qid, (int)Json.Num(Json.Get(obj, "buf")));
                    form.BeginInvoke((Action)delegate { Views.For(form, qid); CanvasView c = form.CanvasFor(qid); if (c != null) c.Invalidate(); });
                    continue;
                }
                if (kind == "clipboard")
                {
                    // std.app.26 (ADR 0982): the app puts text on the system clipboard (an STA call, so on the form's thread).
                    string t = Json.Text(Json.Get(obj, "text"));
                    form.BeginInvoke((Action)delegate { try { if (t.Length > 0) Clipboard.SetText(t); else Clipboard.Clear(); } catch (Exception) { } });
                    continue;
                }
                if (kind == "open")
                {
                    // std.app.47: a URL, or a file path, the way the shell opens it.
                    string openTarget = Json.Text(Json.Get(obj, "url"));
                    try { if (openTarget.Length > 0) Process.Start(new ProcessStartInfo(openTarget) { UseShellExecute = true }); } catch (Exception) { }
                    continue;
                }
                if (kind == "reveal")
                {
                    // std.app.48: the file selected in Explorer.
                    string revealPath = Json.Text(Json.Get(obj, "path"));
                    try { if (revealPath.Length > 0) Process.Start("explorer.exe", "/select,\"" + revealPath.Replace('/', '\\') + "\""); } catch (Exception) { }
                    continue;
                }
                if (kind == "rumble")
                {
                    // std.gfx.17
                    Pads.Rumble((int)Json.Num(Json.Get(obj, "pad")), Json.Num(Json.Get(obj, "low")),
                        Json.Num(Json.Get(obj, "high")), (int)Json.Num(Json.Get(obj, "ms")));
                    continue;
                }
                if (kind == "awake")
                {
                    // std.app.49: no idle sleep while on (SetThreadExecutionState on the form's thread).
                    bool awakeOn = Json.Flag(Json.Get(obj, "on"));
                    form.BeginInvoke((Action)delegate { Awake.Set(awakeOn); });
                    continue;
                }
                if (kind == "notify")
                {
                    // std.app.45: a system notification; `notify_ask` needs nothing on Windows.
                    string nt = Json.Text(Json.Get(obj, "title")), nb = Json.Text(Json.Get(obj, "body"));
                    form.BeginInvoke((Action)delegate { try { Notify.Post(form, nt, nb); } catch (Exception) { } });
                    continue;
                }
                if (kind == "drag") { form.BeginInvoke((Action)delegate { Views.Now(form); form.BeginDrag(); }); continue; }
                if (kind == "zoom") { form.BeginInvoke((Action)delegate { Views.Now(form); form.Zoom(); }); continue; }
                if (kind == "measure") { AnswerMeasure(Json.Get(obj, "runs") as List<object> ?? new List<object>()); continue; }
                if (kind != "view") continue;
                if (first)
                {
                    first = false;
                    if (Json.Num(Json.Get(obj, "v")) != 1)
                    {
                        Console.Error.WriteLine("AIL App Host: the program speaks another protocol version");
                        break;
                    }
                }
                string title = Json.Text(Json.Get(obj, "title"));
                string focus = Json.Text(Json.Get(obj, "focus"));
                bool hover = Json.Flag(Json.Get(obj, "hover"));
                bool edge = Json.Flag(Json.Get(obj, "edge"));
                bool drops = Json.Flag(Json.Get(obj, "drops"));
                List<object> early = firstMenus;
                firstMenus = null;
                object zobj = Json.Get(obj, "size");
                int zw = (int)Json.Num(Json.Get(zobj, "w")), zh = (int)Json.Num(Json.Get(zobj, "h"));
                object least = Json.Get(obj, "min");
                int lw = (int)Json.Num(Json.Get(least, "w")), lh = (int)Json.Num(Json.Get(least, "h"));
                bool full = Json.Flag(Json.Get(obj, "fullscreen"));
                Node tree = Node.Decode(Json.Get(obj, "tree"));
                viewSeq++;
                var job = new Views.Job();
                job.Title = title; job.Focus = focus; job.Hover = hover; job.Edge = edge; job.Drops = drops;
                job.Hold = Json.Flag(Json.Get(obj, "hold"));
                job.Pads = Json.Flag(Json.Get(obj, "pads"));
                job.Menus = early; job.W = zw; job.H = zh; job.Tree = tree; job.Seq = viewSeq;
                job.LeastW = lw; job.LeastH = lh; job.Full = full;
                object back = Json.Get(obj, "background");
                if (back is double) job.Back = CanvasView.Rgb((int)(double)back);
                // Only the newest waiting view is drawn (std.app.40).
                Views.Offer(form, job);
            }
            form.BeginInvoke((Action)delegate { Application.Exit(); });
        });
        reader.IsBackground = true;
        // A program sends its first view at once, and a line is handed to the window's thread, so there must be a window by then.
        bool reading = false; // the window can be made again
        form.HandleCreated += delegate { if (!reading) { reading = true; reader.Start(); } };
        Application.Run(form);
    }
}
