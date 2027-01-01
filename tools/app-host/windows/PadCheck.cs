// Reads sample reports of Sony's pads through the host's `SonyPad` (std.gfx.11), with no pad and no window.
// Built with Host.cs by pad-check.ps1.

using System;

static class PadCheck
{
    static int red = 0;

    // A report of `length` bytes with sticks at rest and no direction, then `set` as index, value pairs.
    static byte[] Report(int length, byte id, int stick, int face, params int[] set)
    {
        var r = new byte[length];
        r[0] = id;
        for (int i = 0; i < 4; i++) r[stick + i] = 128;
        r[face] = 8;
        for (int i = 0; i < set.Length; i += 2) r[set[i]] = (byte)set[i + 1];
        return r;
    }

    static void Want(string name, string got, string want)
    {
        if (got == want) return;
        red++;
        Console.WriteLine("RED " + name + ": " + (got ?? "nothing") + ", want " + (want ?? "nothing"));
    }

    static int Main()
    {
        const uint Four = 0x09CC, Sense = 0x0CE6;
        string rest = "0,0.000,0.000,0.000,0.000,0.000,0.000";
        Want("DualShock 4 at rest", SonyPad.State(Four, Report(64, 1, 1, 5)), rest);
        // Cross and up-right, L1 and options, left stick full up, right trigger full.
        string held = "9361,0.000,1.000,0.000,0.000,0.000,1.000";
        Want("DualShock 4, USB", SonyPad.State(Four, Report(64, 1, 1, 5, 2, 0, 5, 0x21, 6, 0x21, 9, 255)), held);
        Want("DualShock 4, Bluetooth in full", SonyPad.State(Four, Report(78, 0x11, 3, 7, 4, 0, 7, 0x21, 8, 0x21, 11, 255)), held);
        Want("DualSense, USB", SonyPad.State(Sense, Report(64, 1, 1, 8, 2, 0, 8, 0x21, 9, 0x21, 6, 255)), held);
        Want("DualSense, Bluetooth in brief", SonyPad.State(Sense, Report(78, 1, 1, 5, 2, 0, 5, 0x21, 6, 0x21, 9, 255)), held);
        Want("DualSense, Bluetooth in full", SonyPad.State(Sense, Report(78, 0x31, 2, 9, 3, 0, 9, 0x21, 10, 0x21, 7, 255)), held);
        // Square, circle and triangle with no direction; left and down; the other buttons.
        Want("the other buttons", SonyPad.State(Four, Report(64, 1, 1, 5, 5, 0xD8, 6, 0xD2)), "878,0.000,0.000,0.000,0.000,0.000,0.000");
        Want("the right stick and the left trigger", SonyPad.State(Four, Report(64, 1, 1, 5, 3, 255, 4, 255, 8, 255)),
            "0,0.000,0.000,1.000,-1.000,1.000,0.000");
        Want("a small lean", SonyPad.State(Four, Report(64, 1, 1, 5, 1, 140, 3, 120)), rest);
        Want("another report", SonyPad.State(Sense, Report(64, 5, 1, 8)), null);
        Want("a short report", SonyPad.State(Four, new byte[] { 1, 128, 128 }), null);
        if (!SonyPad.Is(0x054C, 0x05C4) || SonyPad.Is(0x045E, 0x05C4)) { red++; Console.WriteLine("RED which pads"); }
        Console.WriteLine(red == 0 ? "pad check: GREEN" : "pad check: RED " + red);
        return red == 0 ? 0 : 1;
    }
}
