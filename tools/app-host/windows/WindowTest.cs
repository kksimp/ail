// Works the Windows host's own window from inside its process: the menu bar (std.app.50), dropped files
// (std.app.51), web fonts (std.app.3) and views sent faster than they are drawn (std.app.40). It sends no mouse or keyboard input and reads no screen, so it also runs on a machine where nobody
// is signed in, such as an SSH session. window-test.ps1 compiles it together with Host.cs.
//   WindowTest.exe [PICTURE.png]     the window with its menu bar is drawn into PICTURE.png
//   WindowTest.exe fonts N           only the web fonts, sent in the Nth order; window-test.ps1 starts it several
//                                    times, since a fault here can differ from one start to the next
// Prints `window test: GREEN`, or `window test: RED ...` and exits 1.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;

static class WindowTest
{
    const string Menus = "[{\"title\":\"File\",\"entries\":["
        + "{\"kind\":\"item\",\"id\":\"save\",\"label\":\"Save\",\"checked\":false,\"enabled\":true,\"key\":\"cmd+s\"},"
        + "{\"kind\":\"separator\",\"id\":\"\",\"label\":\"\",\"checked\":false,\"enabled\":true},"
        + "{\"kind\":\"item\",\"id\":\"close\",\"label\":\"Close\",\"checked\":false,\"enabled\":false,\"key\":\"cmd+w\"},"
        + "{\"kind\":\"item\",\"id\":\"run\",\"label\":\"Run\",\"checked\":true,\"enabled\":true,\"key\":\"f5\"}]},"
        + "{\"title\":\"View\",\"entries\":[{\"kind\":\"item\",\"id\":\"zoom\",\"label\":\"Zoom\",\"checked\":false,\"enabled\":true,\"key\":\"\"}]}]";
    const string Tree = "{\"kind\":\"Canvas\",\"id\":\"page\",\"w\":0,\"h\":0,\"ops\":[{\"kind\":\"Fill\",\"x\":0,\"y\":0,\"w\":300,\"h\":200,\"color\":3368601}]}";
    const BindingFlags Hidden = BindingFlags.NonPublic | BindingFlags.Instance;

    static readonly MemoryStream sent = new MemoryStream();
    static readonly List<string> failed = new List<string>();

    /// The events the host sent since the last call.
    static string Sent()
    {
        string s = Encoding.UTF8.GetString(sent.ToArray());
        sent.SetLength(0);
        return s;
    }

    static void Check(string what, bool ok, string saw)
    {
        Console.WriteLine((ok ? "ok   " : "FAIL ") + what);
        if (!ok) failed.Add(what + "; saw: " + saw.Trim());
    }

    static object Call(object on, string name, params object[] args)
    {
        for (Type t = on.GetType(); t != null; t = t.BaseType)
            foreach (MethodInfo m in t.GetMethods(Hidden | BindingFlags.DeclaredOnly))
                if (m.Name == name && m.GetParameters().Length == args.Length) return m.Invoke(on, args);
        throw new MissingMethodException(on.GetType().Name, name);
    }

    /// The key goes in at the canvas and up to the window, as WinForms passes a pressed key.
    static bool Press(Control at, Keys key)
    {
        return (bool)Call(at, "ProcessCmdKey", Message.Create(at.Handle, 0x0100, (IntPtr)(int)(key & Keys.KeyCode), IntPtr.Zero), key);
    }

    static DragDropEffects Drag(Form form, string handler, IDataObject data, Point at)
    {
        var e = new DragEventArgs(data, 0, at.X, at.Y, DragDropEffects.Copy, DragDropEffects.None);
        Call(form, handler, e);
        return e.Effect;
    }

    static CanvasView Canvas(Form form)
    {
        foreach (CanvasView c in CanvasView.All) if (!c.IsDisposed && c.FindForm() == form) return c;
        throw new InvalidOperationException("the window has no canvas");
    }

    static int Bars(Form form)
    {
        int n = 0;
        foreach (Control c in form.Controls) if (c is MenuStrip) n++;
        return n;
    }

    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, int msg, IntPtr w, IntPtr l);

    static volatile bool floodStop;
    static long floodLast;

    static double Now()
    {
        return System.Diagnostics.Stopwatch.GetTimestamp() * 1000.0 / System.Diagnostics.Stopwatch.Frequency;
    }

    /// Runs the window's messages until `sent` holds `mark` or `ms` pass; the milliseconds it took, or -1.
    /// What was sent is added to `all`.
    static double Until(string mark, double ms, StringBuilder all)
    {
        double from = Now();
        while (Now() - from < ms)
        {
            Application.DoEvents();
            all.Append(Sent());
            if (all.ToString().Contains(mark)) return Now() - from;
            Thread.Sleep(1);
        }
        return -1;
    }

    /// std.app.40: views that come faster than they are drawn. Only the newest waiting one is drawn, and a key
    /// press and closing the window do not wait behind the others. The key and the close are posted to the
    /// window, as a program without a desktop can; input from a real keyboard is not tried here.
    static void Flood(HostForm form)
    {
        // A canvas that takes a while to draw: 6,000 rectangles.
        var ops = new StringBuilder();
        for (int i = 0; i < 6000; i++)
            ops.Append(i == 0 ? "" : ",").Append("{\"kind\":\"Fill\",\"x\":").Append(i % 300).Append(",\"y\":").Append(i % 200).Append(",\"w\":40,\"h\":30,\"color\":").Append(1000 + i).Append("}");
        Node heavy = Node.Decode(Json.Parse("{\"kind\":\"Canvas\",\"id\":\"page\",\"w\":0,\"h\":0,\"ops\":[" + ops + "]}"));
        form.ShowView("flood", "page", heavy, false, false, false);
        Application.DoEvents();
        Sent();
        CanvasView page = Canvas(form);
        // When the key and the close reach the window, on its own thread.
        double keyAt = -1, closeAt = -1;
        KeyEventHandler pressed = delegate { if (keyAt < 0) keyAt = Now(); };
        FormClosingEventHandler stay = delegate (object o, FormClosingEventArgs e) { if (closeAt < 0) closeAt = Now(); e.Cancel = true; };
        page.KeyDown += pressed;
        form.FormClosing += stay;
        long before = Views.Skipped;
        floodLast = 0;
        floodStop = false;
        var sender = new Thread(delegate ()
        {
            long seq = 100;
            while (!floodStop)
            {
                var job = new Views.Job();
                job.Title = "flood"; job.Focus = "page"; job.Tree = heavy; job.Seq = ++seq;
                Views.Offer(form, job);
                Interlocked.Exchange(ref floodLast, seq);
            }
        });
        sender.IsBackground = true;
        // The key and the close are posted from a thread of their own: while views flood in, the window's
        // thread never runs out of messages, so it cannot post them itself.
        IntPtr pageHandle = page.Handle, formHandle = form.Handle;
        double keyAsked = 0, closeAsked = 0;
        var poster = new Thread(delegate ()
        {
            Thread.Sleep(400);
            keyAsked = Now();
            PostMessage(pageHandle, 0x0100, (IntPtr)(int)Keys.Left, IntPtr.Zero);
            Thread.Sleep(600);
            closeAsked = Now();
            PostMessage(formHandle, 0x0010, IntPtr.Zero, IntPtr.Zero);
            Thread.Sleep(600);
            floodStop = true;
        });
        poster.IsBackground = true;
        sender.Start();
        poster.Start();
        var all = new StringBuilder();
        while (poster.IsAlive || sender.IsAlive)
        {
            Application.DoEvents();
            all.Append(Sent());
            Thread.Sleep(1);
        }
        long final = Interlocked.Read(ref floodLast);
        double end = Until("\"frame\":" + final + ",", 5000, all);
        double key = keyAt < 0 ? -1 : keyAt - keyAsked, close = closeAt < 0 ? -1 : closeAt - closeAsked;
        bool closing = closeAt >= 0;
        page.KeyDown -= pressed;
        form.FormClosing -= stay;
        long skipped = Views.Skipped - before, sentViews = final - 100;
        long drawn = 0, prev = 0;
        bool rising = true;
        foreach (string line in all.ToString().Split(new[] { '\n' }, StringSplitOptions.RemoveEmptyEntries))
        {
            if (!line.Contains("\"kind\":\"presented\"")) continue;
            long f = (long)Json.Num(Json.Get(Json.Parse(line), "frame"));
            if (f <= prev) rising = false;
            prev = f;
            drawn++;
        }
        string saw = sentViews + " views sent, " + drawn + " drawn, " + skipped + " skipped, key after " + key.ToString("0") + " ms, close after " + close.ToString("0") + " ms";
        Console.WriteLine("     " + saw);
        Check("views came faster than they were drawn, and the waiting ones were skipped", skipped > 0 && drawn > 0 && drawn + skipped <= sentViews, saw);
        Check("a key press arrives within 500 ms while views flood in", key >= 0 && key < 500, saw);
        Check("closing the window arrives within 500 ms while views flood in", close >= 0 && close < 500 && closing, saw);
        Check("presented numbers rise and the last view sent is the last drawn", rising && end >= 0 && prev == final, saw + ", last presented " + prev + " of " + final);
    }

    static void Steps(HostForm form, string picture)
    {
        Node tree = Node.Decode(Json.Parse(Tree));
        form.ShowMenus(Json.Parse(Menus) as List<object>);
        form.ShowView("window test", "", tree, false, false, true);
        Application.DoEvents();
        Sent();

        MenuStrip bar = form.MainMenuStrip;
        Check("the menu bar has File and View", bar != null && bar.Items.Count == 2 && bar.Items[0].Text == "File", bar == null ? "no bar" : bar.Items.Count + " menus");
        if (bar == null) return;
        CanvasView page = Canvas(form);
        int top = form.PointToClient(page.PointToScreen(Point.Empty)).Y;
        Check("the bar is above the canvas", bar.Height > 0 && top >= bar.Bottom, "bar " + bar.Bounds + ", canvas at " + top);
        var file = (ToolStripMenuItem)bar.Items[0];
        var save = (ToolStripMenuItem)file.DropDownItems[0];
        var close = (ToolStripMenuItem)file.DropDownItems[2];
        var run = (ToolStripMenuItem)file.DropDownItems[3];
        Check("Save shows Ctrl+S, Close is grey, Run is ticked", save.ShortcutKeyDisplayString == "Ctrl+S" && !close.Enabled && run.Checked, save.ShortcutKeyDisplayString);

        save.PerformClick();
        string s = Sent();
        Check("a click on Save is a popup event", s == "{\"kind\":\"popup\",\"id\":\"menubar\",\"text\":\"save\"}\n", s);
        bool took = Press(page, Keys.Control | Keys.S);
        s = Sent();
        Check("Ctrl+S is the same event, once", took && s == "{\"kind\":\"popup\",\"id\":\"menubar\",\"text\":\"save\"}\n", s);
        took = Press(page, Keys.F5);
        s = Sent();
        Check("F5 is Run", took && s.Contains("\"text\":\"run\""), s);
        took = Press(page, Keys.Control | Keys.W);
        s = Sent();
        Check("the shortcut of a grey entry is left to the app", !took && s == "", s);

        if (picture.Length > 0)
            using (var bmp = new Bitmap(form.Width, form.Height))
            {
                form.DrawToBitmap(bmp, new Rectangle(0, 0, form.Width, form.Height));
                bmp.Save(picture, System.Drawing.Imaging.ImageFormat.Png);
            }

        Check("the window takes drops", form.AllowDrop, "AllowDrop is false");
        string a = Path.Combine(Path.GetTempPath(), "one.txt"), b = Path.Combine(Path.GetTempPath(), "two words.txt");
        var files = new DataObject(DataFormats.FileDrop, new string[] { a, b });
        Point at = page.PointToScreen(new Point(Dpi.Px(30), Dpi.Px(40)));
        Check("files over the window show a copy", Drag(form, "OnDragEnter", files, at) == DragDropEffects.Copy, "another effect");
        Check("text over the window is refused", Drag(form, "OnDragEnter", new DataObject(DataFormats.Text, "hello"), at) == DragDropEffects.None, "another effect");
        Drag(form, "OnDragDrop", files, at);
        string[] lines = Sent().Split(new[] { '\n' }, StringSplitOptions.RemoveEmptyEntries);
        s = string.Join(" ", lines);
        bool right = lines.Length == 2;
        for (int i = 0; right && i < 2; i++)
        {
            object e = Json.Parse(lines[i]);
            right = Json.Text(Json.Get(e, "kind")) == "open" && Json.Text(Json.Get(e, "id")) == "page" && Json.Text(Json.Get(e, "text")) == (i == 0 ? a : b)
                && Math.Abs(Json.Num(Json.Get(e, "x")) - 30) <= 1 && Math.Abs(Json.Num(Json.Get(e, "y")) - 40) <= 1;
        }
        Check("two dropped files are two open events at the point in the canvas", right, s);
        Drag(form, "OnDragDrop", files, new Point(at.X, form.PointToScreen(Point.Empty).Y + bar.Height / 2));
        s = Sent();
        Check("a drop on the menu bar names no canvas", s.Contains("\"id\":\"\"") && s.Contains("\"x\":0,\"y\":0"), s);

        form.ShowView("window test", "", tree, false, true, false);
        Application.DoEvents();
        Sent();
        Check("edge mode hides the bar", EdgeMode.On && Bars(form) == 0 && form.MainMenuStrip == null, "edge " + EdgeMode.On + ", " + Bars(form) + " bars");
        Check("a view without drops refuses files", !form.AllowDrop, "AllowDrop is true");
        took = Press(Canvas(form), Keys.Control | Keys.S);
        s = Sent();
        Check("Ctrl+S still works in edge mode", took && s.Contains("\"text\":\"save\""), s);

        form.ShowMenus(new List<object>());
        took = Press(Canvas(form), Keys.Control | Keys.S);
        s = Sent();
        Check("no menus, no shortcut", !took && s == "", s);
    }

    // Font files of Windows: the id each is sent under, the file, its family and its one face.
    static readonly string[][] Faces = {
        new[] { "t", "times.ttf", "Times New Roman", "" },
        new[] { "a", "arial.ttf", "Arial", "" },
        new[] { "c", "cour.ttf", "Courier New", "" },
        new[] { "b", "arialbd.ttf", "Arial", "b" },
        new[] { "g", "georgia.ttf", "Georgia", "" },
        new[] { "i", "timesi.ttf", "Times New Roman", "i" },
        new[] { "v", "verdana.ttf", "Verdana", "" },
        new[] { "m", "comic.ttf", "Comic Sans MS", "" },
        new[] { "r", "trebuc.ttf", "Trebuchet MS", "" },
        new[] { "d", "courbd.ttf", "Courier New", "b" },
    };

    /// A line of text drawn as the canvas draws a `Str`, as gray values.
    static byte[] Picture(Font f)
    {
        using (var bmp = new Bitmap(420, 60))
        using (Graphics g = Graphics.FromImage(bmp))
        {
            g.Clear(Color.White);
            TextMode.Apply(g);
            TextMode.Draw(g, "Hamburgefonstiv 0123 Qg", f, Color.Black, 4, 4);
            var gray = new byte[bmp.Width * bmp.Height];
            for (int y = 0, k = 0; y < bmp.Height; y++)
                for (int x = 0; x < bmp.Width; x++, k++)
                {
                    Color c = bmp.GetPixel(x, y);
                    gray[k] = (byte)((c.R + c.G + c.B) / 3);
                }
            return gray;
        }
    }

    static long Apart(byte[] a, byte[] b)
    {
        long sum = 0;
        for (int i = 0; i < a.Length; i++) sum += Math.Abs(a[i] - b[i]);
        return sum;
    }

    /// Web fonts (std.app.3): text in `web:<id>` must look like the installed font of that file more than like any
    /// other font here or the host's own. The files are sent from a second thread, as the host's reader does.
    static void WebFonts(int order)
    {
        string dir = Environment.GetEnvironmentVariable("AIL_TEST_FONTS") ?? Environment.GetFolderPath(Environment.SpecialFolder.Fonts);
        var faces = new List<string[]>();
        for (int i = 0; i < Faces.Length; i++)
        {
            string[] one = Faces[(i * 3 + order) % Faces.Length];
            // The picture to compare with is drawn in the installed font.
            if (File.Exists(Path.Combine(dir, one[1])) && new Font(one[2], 22, Style(one), GraphicsUnit.Pixel).Name == one[2]) faces.Add(one);
            else Console.WriteLine("skip web font: no " + one[1] + " or it is not installed as " + one[2]);
        }
        if (faces.Count < 4) { Check("four font files or more to send", false, faces.Count + " in " + dir); return; }
        var reader = new Thread(delegate ()
        {
            foreach (string[] one in faces) Fonts.Store(one[0], Convert.ToBase64String(File.ReadAllBytes(Path.Combine(dir, one[1]))));
        });
        reader.Start();
        reader.Join();
        var names = new StringBuilder();
        bool named = true;
        foreach (string[] one in faces)
        {
            string got = Fonts.WebFamily(one[0]);
            names.Append(one[0] + "=" + got + " ");
            named = named && got == one[2];
        }
        Check("each web font has the family of its own file", named, names.ToString());

        // Alone: the only file of its family that was sent. Together: files of one family, each with its own face.
        var alone = new StringBuilder();
        var together = new StringBuilder();
        for (int round = 0; round < 3; round++)
        {
            float px = 22 + round * 3; // a new size makes new fonts
            var like = new Dictionary<string, byte[]>();
            foreach (string[] one in faces) like[one[0]] = Picture(new Font(one[2], px, Style(one), GraphicsUnit.Pixel));
            like["the host's own font"] = Picture(Fonts.Get("sans", px, false, false, false));
            foreach (string[] one in faces)
            {
                int kin = 0;
                foreach (string[] other in faces) if (other[2] == one[2]) kin++;
                string nearest = "";
                long least = long.MaxValue;
                try
                {
                    byte[] saw = Picture(Fonts.Get("web:" + one[0], px, false, false, false));
                    nearest = one[0];
                    least = Apart(saw, like[one[0]]);
                    foreach (var pair in like)
                    {
                        long d = Apart(saw, pair.Value);
                        if (d < least) { least = d; nearest = pair.Key; }
                    }
                }
                catch (Exception e) { nearest = e.Message; }
                if (nearest != one[0]) (kin > 1 ? together : alone).Append(one[1] + " at " + px + " drawn as " + nearest + "; ");
            }
            GC.Collect();
            GC.WaitForPendingFinalizers();
        }
        Check("each web font is drawn in its own typeface", alone.Length == 0, alone.ToString());
        Check("web fonts of one family keep their own faces", together.Length == 0, together.ToString());
    }

    static FontStyle Style(string[] face)
    {
        return face[3] == "b" ? FontStyle.Bold : face[3] == "i" ? FontStyle.Italic : FontStyle.Regular;
    }

    /// A font that comes after text was measured in it, one sent again and one replaced under its id (std.app.3).
    static void WebFontsLater()
    {
        string dir = Environment.GetEnvironmentVariable("AIL_TEST_FONTS") ?? Environment.GetFolderPath(Environment.SpecialFolder.Fonts);
        // The first was sent under no id before, the second is what `web:b` draws in.
        string first = Path.Combine(dir, "tahoma.ttf"), second = Path.Combine(dir, "arialbd.ttf");
        if (!File.Exists(first) || !File.Exists(second)) { Console.WriteLine("skip late web fonts: no tahoma.ttf or arialbd.ttf"); return; }
        byte[] own = Picture(Fonts.Get("sans", 24, false, false, false));
        Check("a web font not sent yet is drawn in sans", Apart(Picture(Fonts.Get("web:late", 24, false, false, false)), own) == 0, "another font");
        Fonts.Store("late", "bm90IGEgZm9udA==");
        byte[] half = File.ReadAllBytes(first);
        Array.Resize(ref half, half.Length / 2);
        Fonts.Store("late", Convert.ToBase64String(half));
        // And one that lists its tables, all of them empty: Windows is asked and refuses it.
        byte[] blank = File.ReadAllBytes(second);
        int body = 12 + 16 * (blank[4] << 8 | blank[5]);
        Array.Clear(blank, body, blank.Length - body);
        for (int n = 0; n < 3; n++) { blank[blank.Length - 1] = (byte)n; Fonts.Store("late", Convert.ToBase64String(blank)); }
        Check("data that is no font changes nothing", Apart(Picture(Fonts.Get("web:late", 24, false, false, false)), own) == 0, "another font");
        Fonts.Store("late", Convert.ToBase64String(File.ReadAllBytes(first)));
        string saw = Fonts.Get("web:late", 24, false, false, false).Name;
        Check("a web font is used from when it comes", saw == "Tahoma", saw);
        Font before = Fonts.Get("web:late", 24, false, false, false);
        Fonts.Store("late", Convert.ToBase64String(File.ReadAllBytes(first)));
        Check("the same file sent again changes nothing", ReferenceEquals(before, Fonts.Get("web:late", 24, false, false, false)), "a new font");
        Fonts.Store("late", Convert.ToBase64String(File.ReadAllBytes(second)));
        // The second has a bold face alone. Windows may call it regular when it is asked for that, so what counts
        // is what is drawn.
        Font f = Fonts.Get("web:late", 24, false, false, true);
        byte[] now = Picture(Fonts.Get("web:late", 24, false, false, false));
        long bold = Apart(now, Picture(new Font("Arial", 24, FontStyle.Bold, GraphicsUnit.Pixel)));
        long plain = Apart(now, Picture(new Font("Arial", 24, FontStyle.Regular, GraphicsUnit.Pixel)));
        Check("another file under the same id takes its place", f.Name == "Arial" && f.Underline && bold < plain, f.Name + " " + f.Style + ", " + bold + " from bold, " + plain + " from regular");
        Fonts.Store("late", Convert.ToBase64String(File.ReadAllBytes(first)));
        saw = Fonts.Get("web:late", 24, false, false, false).Name;
        Check("and the first file again takes its own", saw == "Tahoma", saw);
        Fonts.Store("late2", Convert.ToBase64String(File.ReadAllBytes(first)));
        saw = Fonts.Get("web:late2", 24, false, false, false).Name + " " + Fonts.Get("web:late", 24, false, false, false).Name;
        Check("one file under two ids is drawn under both", saw == "Tahoma Tahoma", saw);
    }

    [STAThread]
    static int Main(string[] args)
    {
        // The host's events come here, not to standard output.
        typeof(Outbox).GetField("stdout", BindingFlags.NonPublic | BindingFlags.Static).SetValue(null, sent);
        Dpi.Aware();
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        try
        {
            if (args.Length == 2 && args[0] == "fonts") { WebFonts(int.Parse(args[1])); WebFontsLater(); }
            else using (var form = new HostForm())
            {
                form.Show();
                Application.DoEvents();
                Steps(form, args.Length > 0 ? args[0] : "");
                WebFonts(0);
                WebFontsLater();
                Flood(form);
            }
        }
        catch (Exception e) { failed.Add(e.ToString()); }
        foreach (string f in failed) Console.WriteLine("window test: RED " + f);
        if (failed.Count == 0) Console.WriteLine("window test: GREEN");
        return failed.Count == 0 ? 0 : 1;
    }
}
