#!/usr/bin/env bash
# Checks the app's menu bar (std.app.50) on the macOS host the way Finder starts an app (kksimp/ail#3185): puts a small
# program with a File and a Step menu in an app bundle in launcher mode (std.app.46), opens it in the background, brings
# it to the front after four seconds, and reads what the menu bar holds until it quits by itself. Needs a signed-in
# desktop but nobody at it; a window shows for about 12 seconds and takes the front. From the repository root:
#   tools/app-host/macos/menu-check.sh
# The last line is `menu-check: GREEN` or `menu-check: RED ...`.
set -uo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
red() { echo "menu-check: RED $1"; exit 1; }
"$here/run.sh" || red "the host did not build"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

cat >"$tmp/menus.ail" <<'AIL'
use std.app

struct Demo
    text str

impl app.App for Demo
    fn update(mut self, ev app.Event)
        if ev.kind == Edit
            self.text = ev.text

    fn view(self) app.Node
        app.field("words", self.text, "words")

    fn title(self) str
        "Menus"

    fn menu_bar(self) List[app.BarMenu]
        [
            app.bar_menu("File", [app.menu_command("open", "Open…", "cmd+o")]),
            app.bar_menu("Step", [app.menu_command("next", "Next", "cmd+right")]),
        ]

fn main() ! app.AppError
    mut d := Demo(text: "")
    app.run(mut d)?
AIL
app="$tmp/AIL Menu Check.app"
mkdir -p "$app/Contents/MacOS"
"$root/ail" build "$tmp/menus.ail" -o "$app/Contents/MacOS/menus" || red "the program did not build"
cp "$here/build/AIL App Host.app/Contents/MacOS/AILAppHost" "$here/build/AIL App Host.app/Contents/MacOS/ail-app-relay" "$app/Contents/MacOS/"
cat >"$app/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>AILAppHost</string>
<key>CFBundleIdentifier</key><string>us.voltare.ail.menu-check</string>
<key>CFBundleName</key><string>AIL Menu Check</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>LSMinimumSystemVersion</key><string>13.0</string>
<key>AILProgram</key><string>menus</string>
</dict></plist>
PLIST
codesign --force --deep --sign - "$app" 2>/dev/null
open -g -n --env AIL_APP_MENU_REPORT="$tmp/report" "$app" || red "the app did not open"
sleep 4
open "$app"
for _ in $(seq 20); do
    sleep 1
    [ "$(grep -c ' bar ' "$tmp/report" 2>/dev/null)" = 24 ] && break
done
cat "$tmp/report" 2>/dev/null || red "the host wrote no report"
# The last two seconds, in front: the app's menus and the host's own, with their shortcuts (Undo, Redo, Cut, Copy,
# Paste and Select All in Edit; macOS adds a few of its own there).
last="$(grep ' bar ' "$tmp/report" | tail -n 4)"
[ "$(printf '%s\n' "$last" | grep -c ' bar front ')" = 4 ] || red "the app was not in front at the end"
want='AIL Menu Check\([0-9]+\) File\([1-9]\) Edit\(([6-9]|1[0-9])\) Step\([1-9]\) Window\([0-9]+\)$'
[ "$(printf '%s\n' "$last" | grep -Ec "$want")" = 4 ] || red "the bar is not: AIL Menu Check, File, Edit, Step, Window"
echo "menu-check: GREEN"
