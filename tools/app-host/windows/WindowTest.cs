// Works the Windows host's own window from inside its process: the menu bar (std.app.50) and dropped files
// (std.app.51). It sends no mouse or keyboard input and reads no screen, so it also runs on a machine where nobody
// is signed in, such as an SSH session. window-test.ps1 compiles it together with Host.cs.
//   WindowTest.exe [PICTURE.png]     the window with its menu bar is drawn into PICTURE.png
// Prints `window test: GREEN`, or `window test: RED ...` and exits 1.
using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Text;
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
            using (var form = new HostForm())
            {
                form.Show();
                Application.DoEvents();
                Steps(form, args.Length > 0 ? args[0] : "");
            }
        }
        catch (Exception e) { failed.Add(e.ToString()); }
        foreach (string f in failed) Console.WriteLine("window test: RED " + f);
        if (failed.Count == 0) Console.WriteLine("window test: GREEN");
        return failed.Count == 0 ? 0 : 1;
    }
}
