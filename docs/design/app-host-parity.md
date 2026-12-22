# std.app host parity: macOS, Linux, Windows

Status: working table for v0.1.0 slice P6 (2026-11-10, ail main). One row per op, node, protocol line and event of the macOS host's `tools/app-host/macos/Sources/Protocol.swift`, with what `tools/app-host/linux/host.c` and `tools/app-host/windows/Host.cs` do. **Linux owners add the Linux column; the Windows lane owns the Windows column.** "yes" means implemented and covered by `tests/ui/host_conformance.txt` or a manual check named in the notes; "no" is a gap to fill before the tag; "not on main" means the rule is not in `docs/spec/` (std.app.28, .29, .32, .34 are 0.2 work, [ADR 1035](../decisions/1035-v0-1-0-freeze-and-release-candidate.md)).

Conformance: `tests/ui/host_conformance.txt` is the script every host must pass without an AIL toolchain. `tests/ui/host_conformance.sh PLATFORM HOST...` plays it on macOS and Linux; `tools/app-host/windows/smoke.ps1` plays it on Windows and adds the Windows-only checks: the menu bar and file drop from inside the window's process (`window-test.ps1`, needs no desktop) and the surface mapping (skipped, and said so, when nobody is signed in: Windows paints no window then).

## Nodes and ops (std.app.2-3, .19)

| Item | Rule | macOS | Linux | Windows |
|---|---|---|---|---|
| Label, Button, Field, Toggle, Column, Row, Spacer, Canvas | std.app.2 | yes | yes | yes |
| Str, Fill, Stroke, Clip, Unclip | std.app.3 | yes | yes | yes |
| Pic, Bitmap | std.app.3 | yes | yes | yes |
| Shade | std.app.19 | yes | yes | yes |
| Cursor (pointer shape over a rectangle) | std.app.41 | yes | yes (GDK named cursors) | yes |
| Tip (tooltip over a rectangle) | std.app.42 | yes (tool tip rects) | yes (query-tooltip) | yes (ToolTip) |
| Str `underline`, `bold`, `italic` | std.app.3 | yes | yes | yes |
| Str `features` (OpenType features), in `measure` too | std.app.43 | yes (Core Text feature settings) | yes (Pango font features) | no (GDI+ has none; ignored) |

## Lines the program sends

| Line | Rule | macOS | Linux | Windows |
|---|---|---|---|---|
| `view` (title, focus) | std.app.7 | yes | yes | yes |
| `view` `hover` | std.app.16 | yes | yes | yes |
| `view` `edge` | std.app.25 | yes | yes (title bar hidden, ADR 1033) | yes (ADR 1033) |
| `measure` | std.app.13 | yes | yes | yes |
| `popup` | std.app.18 | yes | yes (GtkMenu) | yes (ContextMenuStrip) |
| `menus` (native menu bar) | std.app.50 | yes (NSMenu) | yes (GtkMenuBar; hidden in edge mode, shortcuts kept) | yes (MenuStrip; hidden in edge mode, shortcuts kept) |
| `view` `drops` | std.app.51 | yes | yes (GTK drag destination) | yes (OLE drop) |
| `pick` (file and folder) | std.app.22 | yes | yes (GtkFileChooserDialog) | yes (OpenFileDialog, FolderBrowserDialog) |
| `clipboard` | std.app.26 | yes | yes | yes |
| `drag`, `zoom` | std.app.25 | yes | yes | yes |
| `surface`, `present`, `text` | std.gfx.7-8 | yes | yes (shm file via `path`) | yes (named file mapping, ADR 1044) |
| `lines()` lines the host does not know are skipped | std.app.21 | yes | yes | yes |

## Events the host sends

| Event | Rule | macOS | Linux | Windows |
|---|---|---|---|---|
| `start` (screen_w, screen_h, scale) | std.app.31 | yes | yes | yes |
| `start`, `resize` insets (inset_left, inset_top) | std.app.25 | yes | yes (0, 32 in edge mode) | yes (0, 32) |
| `start`, `resize` inset_right | std.app.33 | not sent (0) | yes (138 in edge mode) | yes (138) |
| `resize` (cell size, screen) | std.app.5, .31 | yes | yes | yes |
| `press`, `edit`, `submit`, `toggle` | std.app.8 | yes | yes | yes |
| `click` with `clicks` | std.app.17 | yes | yes | yes |
| `down`, `up`, pointer capture | std.app.27 | yes | yes (GTK implicit grab) | yes |
| `move`, `leave` | std.app.16 | yes | yes | yes |
| `scroll` | std.app.8 | yes | yes | yes |
| input methods for a canvas with `Caret`; `compose` | std.app.44 | yes (NSTextInputClient) | yes (GtkIMContext) | committed text and window placement (IMM); no `compose` |
| `key` with `repeat` and `code` | std.app.20 | yes | yes | yes |
| `keyup` | std.app.20 | yes | yes | yes |
| `paste` | std.app.23 | yes | yes | yes |
| `measured` | std.app.13 | yes | yes | yes |
| `popup` answer | std.app.18 | yes | yes (GtkMenu) | yes |
| `popup` from the menu bar (`id` `menubar`) | std.app.50 | yes | yes | yes |
| `open` from a file drop | std.app.51 | yes | yes | yes |
| `start`, `resize` `menu_bar` | std.app.50 | `true` | `false` in edge mode | `false` in edge mode |
| `picked`, `pick_error` | std.app.22 | yes | yes (`pick_error` never sent) | yes |
| `appearance` | std.app.30 | yes | yes | yes |
| `vsync` | std.gfx.8 | yes | yes (after each drawn frame) | yes |
| `pad` | std.gfx.11 | yes (GameController) | yes (evdev) | yes (XInput) |
| `close` | std.app.8 | yes | yes | yes |

## Landed after this table was started (#1149-#1153)

std.app.28, .29, .32 and .34 are on main now. Each host got its half in the same chain; the Linux half (`Round`, `Poly`, `Line`, font lists, `sans_line`) is verified by the ail-linux run named in the PR, not by `tests/ui/host_conformance.txt`.

## Windows notes

- **Surface (ADR 1044).** The program creates a named file mapping (`CreateFileMappingA`, name `Local\ail-gfx-PID-TICK`) and sends it as `"name"` in the `surface` line in place of `"path"`; the host opens it with `OpenFileMappingA` and `MapViewOfFile`. Nothing is unlinked. `vsync` is sent after `DwmFlush`, so frames follow the compositor.
- **Gamepads.** `xinput1_4.dll` (else `xinput9_1_0.dll`), polled once per drawn frame, with the XInput deadzones; connected pads are numbered in slot order from 0.
- **Edge mode.** The client area covers the caption (the frame stays: shadow, snapping, resize edges, and Windows 11's rounded corners, asked for with `DWMWA_WINDOW_CORNER_PREFERENCE`); the host draws minimise, maximise and close at the top-right and reports `inset_right` 138, `inset_top` 32. The buttons have no background of their own: the strip draws the canvas under it, and a button is shaded only while hovered (kksimp/ail#2304).
- **First size.** The window's first size fits the monitor's work area, and the window is centred in it, so it never opens under the taskbar (kksimp/ail#2304).
- **Folder chooser.** The classic `FolderBrowserDialog`; the Vista `IFileDialog` picker is a later polish.

## Linux notes

- **Surface.** The program's file is mapped `MAP_SHARED` by `path` as on macOS; each frame is converted from RGBA to cairo's pixel order and painted scaled with nearest-neighbour filtering. A `vsync` follows each drawn frame, which GTK's frame clock paces. `AIL_GFX_REPORT=FILE` appends the same size line the macOS check reads.
- **Gamepads.** evdev, `/dev/input/event*`, rescanned every 2 s and polled once per drawn frame, up to four pads, with a small stick dead zone. The user must be in the `input` group (or the devices otherwise readable); an unreadable device is skipped without a message. Layout is the common Xbox-style one (xpad, hid-generic): `BTN_SOUTH` is `a`, `BTN_EAST` `b`, `BTN_NORTH` `x`, `BTN_WEST` `y`, hat or `BTN_DPAD_*` for the d-pad.
- **Edge mode.** The window opens with the first `view` line. When that view is in edge mode, the window uses client-side decorations with an empty title bar: under a compositor it keeps the theme's shadow, and the host clips the content to 10-point rounded corners (none when maximised or tiled); with no compositor it is square, with no frame. A header bar with the title replaces the empty title bar when the app leaves edge mode. A window that enters edge mode only later is undecorated instead (square, no shadow). The host draws minimise, maximise and close itself at the top-right (46 by 32 points each, no icon theme needed; close turns red when hovered) and resize grips on all four edges and corners, under the controls; `inset_right` is 138 and `inset_top` 32 (kksimp/ail#2303).
- **Menus and choosers.** `popup` uses a `GtkMenu` and answers after the item's `activate`; `pick` uses `GtkFileChooserDialog`, modal and asynchronous.
- **Screenshots and size (kksimp/ail#1752).** `AIL_APP_SIZE=WxH` (points, at least 320x200) sets the initial window size. `AIL_APP_SHOT=FILE.png` writes the window as a PNG once the app has been idle for 400 ms (no protocol line, no draw), again after each later change; `AIL_APP_SHOT_EXIT=1` exits after the first write. The app asks for a size with `App.size()` (std.app.35, ADR 1405); `AIL_APP_SIZE` wins. The macOS and Windows hosts do the same (`shot-check.sh`, `shot-check.ps1`); every host writes the content (client area) only, with no title bar or window frame (kksimp/ail#2237).
- **Web fonts (kksimp/ail#1862).** A face added with `FcConfigAppFontAddFile` is announced to Pango with `pango_fc_font_map_config_changed`, so text already drawn in the fallback face repaints in the web font.
- **App name (kksimp/ail#2334).** `AIL_APP_NAME` sets the window class and Wayland app id (its letters and digits, lower case, as the program name; the name itself as the class), the application name, and the title until the app sends one. The macOS host copies itself once into `~/Library/Caches/us.voltare.ail.apphost/NAME.app` and runs from there, so the Dock and the application menu show the name; the Windows host sets an AppUserModelID made from the name, so the app has its own taskbar group, and uses the name as the title until the app sends one. All three read it beside `AIL_APP_ICON`.
- **Memory.** `tests/ui/host_memory.sh HOST...` checks on macOS and Linux that memory stays level over 300 new pictures of one `Bitmap` id.
- **Conformance.** `tools/app-host/linux/smoke.sh` builds the host, plays `tests/ui/host_conformance.txt` under `xvfb-run` when there is no display, then maps a surface and expects a `vsync`.
