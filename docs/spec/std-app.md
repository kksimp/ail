# Standard library: `std.app` native windows

Chapter key: `std`

> **Status:** Drafted. Specified and implemented in the bootstrap interpreter
> (ADR 0838). Native builds wait for native `proc.start` (std.app.10). The
> macOS host is `tools/app-host/macos`, the Linux host (GTK 3, ADR 0887) `tools/app-host/linux`,
> Windows `tools/app-host/windows`.

An app is a value whose type implements `app.App`. It says what the window
shows as a *view tree* (`view`) and changes its state when something happens
(`update`). A separate *host* program draws the tree with the platform's own
controls and reports what the user does. The two talk over the host's
standard input and output, so no AIL code runs on the host's threads and no
callback crosses a language boundary (`ffi.decl.3`).

**std.app.1** — `use std.app` imports a standard module written in AIL
(`std.ui.19`). Its items are the types `Node`, `Op`, `Event`, `AppError` and
the trait `App`, and the functions below. *(ADR 0838)*

**std.app.2** — `enum Node` is the view tree: `Label(text str)`,
`Button(id str, caption str)`, `Field(id str, value str, hint str)` (one line
of text), `Toggle(id str, caption str, on bool)`, `Column(kids List[Node])`
(top to bottom), `Row(kids List[Node])` (left to right), `Spacer` and
`Canvas(id str, w float, h float, ops List[Op])`. A canvas whose `w` or `h`
is `0.0` fills the space left in that direction. The builders
`label(s)`, `column(kids)`, `row(kids)`, `button(id, caption)`,
`field(id, value, hint)`, `toggle(id, caption, on)` and
`canvas(id, w, h, ops)` give the same values without naming fields
(`type.struct.7`). *(ADR 0838)*

**std.app.3** — `enum Op` is a canvas's display list, drawn in order, in
points from the canvas's top-left corner, colors `0xRRGGBB`:
`Str(x, y, text, font, size, fg, bold, italic, underline)` (`font` is
`mono`, `sans`, `serif` (ADR 0905) or `web:` and the `id` of a `Font`, ADR 0984; `(x, y)` is the text's top-left corner),
`Fill(x, y, w, h, color)`, `Stroke(x1, y1, x2, y2, color, width)`,
`Round`, `Poly` and `Line` (anti-aliased shapes, std.app.32),
`Pic(x, y, w, h, src)` (an image file path or URL),
`Bitmap(x, y, w, h, id, pw, ph, data)` (a `pw` by `ph` image scaled to the
rectangle; `data` is its `R, G, B, A` bytes in standard base64, which
`bitmap_data(rgba List[int])` makes; the host keeps the image under `id`, so an
empty `data` draws the one already sent, and a host that has none under that
`id` draws a placeholder), `Font(id, data)` (a web font: `data` is the bytes of a
TrueType or OpenType file in standard base64; the host keeps it under `id`, and
a `Str` whose `font` is `web:` and that `id` is drawn and measured in it; an
empty `data` keeps the font already sent; a host without the font, or that
cannot read it, draws in `sans`; the op draws nothing itself, ADR 0984), `Clip(x, y, w, h)`
(limits later steps) and `Unclip` (ends the latest `Clip`).
`draw_text(x, y, s, fg)` is a `Str` in `mono` at size 13, and
`draw_rect(x, y, w, h, color)` a `Fill`. *(ADR 0838)*

**std.app.4** — `trait App` has `update(mut self, ev Event)` and
`view(self) Node`, and two methods with defaults: `title(self) str`
(`"AIL"`), the window title, and `focus(self) str` (`""`), the `id` of the
control that should have the keyboard focus; the host moves the focus when
the value changes. *(ADR 0838)*

**std.app.5** — `struct Event` has the fields `kind` (an `EventKind`), `id`,
`text` (both `str`), `x`, `y`, `dx`, `dy`, `cell_w`, `cell_h` (all `float`)
and `ctrl`, `alt`, `shift`, `meta` (all `bool`). Fields that don't apply to a
kind are zero or empty. `enum EventKind` has one variant per kind, named for
its wire name in snake case (`press` is `Press`, `keyup` is `KeyUp`,
`pick_error` is `PickError`), and `Other` for a name the program doesn't
know; `kind_of(name str) EventKind` and `kind_name(kind EventKind) str`
convert (ADR 1068). The kinds are: `start` (the host is ready); `press` (a
button, `id`); `edit` (a field changed: `id`, `text`); `submit` (Return in a
field, `id`); `toggle` (`id`, `text` is `on` or `off`); `click` (in a canvas:
`id`, `x`, `y`, `text` is `left`, `right` or `other`); `scroll` (`id`, the
pointer's `x`, `y` in the canvas, as `click`, and `dx`, `dy` in points,
positive `dy` when the content should move up); `key` (in a
canvas: `id`, `text` is a name or character as in `std.ui.7`, with `meta`
for Command; the Mac's Help key is `insert`, and a key with neither a name
nor a character, such as F13, sends nothing); `resize` (a canvas's size: `id`, `dx` wide, `dy` high, and
`cell_w`, `cell_h`, the size of one character of `mono` at 13 points); and
`close` (the window closed). `event(kind EventKind)` makes an event with
every other field empty; `press(id)`, `edit(id, value)` and `key(name)` fill in one.
*(ADR 0838, ADR 1068)*

**std.app.6** — `outline(n Node) str` is the tree as indented text, one
node per line: `"text"` for a label, `[caption] #id` for a button,
`<value> #id (hint)` for a field, `[x] caption #id` or `[ ] caption #id` for
a toggle, `column`, `row`, `~` for a spacer, and `canvas #id WxH ops=N`
followed by one line per step. It is how a test or an agent sees a screen
without a window. *(ADR 0838)*

**std.app.7** — The host and the program exchange newline-delimited JSON,
one object per line. The program sends `{"v":1,"t":"view","title":T,
"focus":F,"tree":N}`, where `N` is the `ToJson` form of `Node`
(`json.derive.1`: `{"kind":"Column","kids":[...]}`); `frame(a)` is that
line for app `a`. Every line the program sends carries `"v":1`. *(ADR 0838)*

**std.app.8** — The host sends events as `{"kind":K, ...}` with the fields
of `Event` (std.app.5) that apply; missing members are zero or empty
(`event_from_json(j)`). Its first line also carries `"v":1`. A line that
isn't a JSON object, or whose `kind` is missing or not a kind `EventKind`
names (so `Other`), is skipped. *(ADR 0838, ADR 1068)*

**std.app.9** — `run(mut a T) ! AppError` and
`run_host(mut a T, cmd str, args List[str]) ! AppError`, for any `T` that
implements `App`, start the
host, send the first view, and wait for the host's first line. Then each
event goes to `a.update`, and the view is sent again when its line differs
from the last one sent (std.app.54 says when events that wait are joined). A `close` event is passed to `update`, then the
program closes the host's input, copies the host's standard error to its
own, waits for the host, and returns. The program's own standard output is
free for `print`. `AppError` is `error struct AppError { kind AppKind,
message str }`, where `enum AppKind` is `NoHost` (no host program), `Start`
(it couldn't start), `Version` (its first line lacks `"v":1`),
`HostExited` (it ended before a `close`), and, from `std.attach`, `Listen`
(the attach server couldn't listen) and `Attach` (it couldn't write its
file). *(ADR 0838, ADR 1068)*

**std.app.10** — `run` finds the host with `host_path() str ! AppError`:
the environment variable `AIL_APP_HOST`, else `AIL_ROOT/tools/app-host/
macos/build/AIL App Host.app/Contents/MacOS/AILAppHost`, `AIL_ROOT/tools/app-host/linux/build/ail-app-host`, or `AIL_ROOT/tools/app-host/windows/build/AILAppHost.exe` when that exists,
where the `ail` command sets `AIL_ROOT` to its own directory. `ail run` also sets
`AIL_APP_HOST`, when it is unset, to this system's path above, so a program whose
`caps` keep it to its own files need not look for the host. The host is started with
`proc.start` (`std.proc.4`); a host that can't be started is `AppKind.Start`, and
the message says how to build one. *(ADR 0838, ADR 1900)*

**std.app.11** — `script(mut a T, events List[Event]) List[str]`
passes each event to `update` in order, with no host, and returns
`outline(a.view())` after each one, so `ail test` covers an app's `update`
and `view` without a window. *(ADR 0838)*

**std.app.12** — `app.run_host`, and so `app.run`, has the effect `app`
(`eff.infer.4`) as well as `proc`, `io` and `clock` (for std.app.52); `app` is a capability, so
`ail run --deny app` rejects a program that opens a window
(`eff.cap.1`). `script`, `outline` and the builders have no effects.
*(ADR 0838)*

**std.app.13** — `trait App` also has `measures(self) List[Measure]` (default
empty) and `measured(mut self, runs List[Measure], widths List[float])`
(default does nothing). `struct Measure` is `text`, `font` (`mono`, `sans`, `serif`,
`web:` and a `Font` id, or a `font-family` list, std.app.28), `size`, `bold` and `italic`. After each `update`, while `measures()` is not
empty (at most 4 rounds), `run` sends `{"v":1,"t":"measure","runs":[...]}` with
the same fields per run, and waits for the host's `{"kind":"measured","text":W}`
event, where `W` is each run's advance width in points in the font a `Str` op
of that family, size and weight is drawn in, joined by commas; events that
arrive meanwhile are handled afterwards. If the count is wrong the answer is
dropped. `measured` gets the runs and widths, so the app lays out again. The
headless `script` never measures. *(ADR 0839)*

**std.app.14** — `run_host` reads the host's lines in a task and passes them,
with events other tasks post, through one channel, in arrival order.
`struct Inbox` has `post(ev Event)`; `external(source, data) Event` makes an
event with `kind` `external`, `id` the source and `text` the data. `new_inbox()`
makes an inbox; `run_with(mut a, cmd, args, inbox)` is `run_host` with it, so
the program starts the tasks that post (a server loop, a timer) before the
run and stops them after, in its own block, where their handles live.
`trait App` has `attach(mut self, inbox Inbox)` (default: nothing), called
once before the first `update`. `exited` (the host's pipe closed) fails `run`
with `HostExited`. Headless `script` has no inbox. *(ADR 0861)*

**std.app.15** — `struct Progress` has `done int`, `total int` (`0` when unknown) and `note str`. `progress(source, p) Event` makes an `external` event (`std.app.14`) whose `text` is `progress|done|total|note`; `progress_of(ev) Progress?` reads it back and gives `none` for any other event. *(ADR 0930)*

**std.app.16** — `trait App` has `hover(self) bool` (default `false`). While it is `true` (the `view` line carries `"hover":true`), a host sends `move` (a canvas's `id`, `x`, `y`) at most once per 16 ms with the last position, and `leave` (`id`). A host that can't track the pointer sends neither, so no app may need them. *(ADR 0931)*

**std.app.17** — `Event` has `clicks int`: 1, 2 or 3 for a `click`, `0` for other kinds, from the platform's multi-click timing. *(ADR 0932)*

**std.app.18** — `trait App` has `popup(self) Popup?` (default `none`); `struct Popup` is `id` (the canvas the menu opens over, as in `click`; the answer carries it back), `x`, `y` and `items List[str]`. When it differs from the last one sent, `run` sends `{"v":1,"t":"popup","id":I,"x":X,"y":Y,"items":[...]}`; the host shows its native menu there and answers `{"kind":"popup","id":I,"text":LABEL}`, `text` empty if dismissed. A host with no menu, or no canvas `id`, answers dismissed. `Popup` also has `entries List[MenuEntry]` (default empty): when it is not empty, the line carries `"entries":[{"kind":K,"id":I,"label":L,"checked":C,"enabled":E},...]` with `K` one of `item`, `separator` and `heading`, and the host shows the entries in place of `items`: a separator line, a heading the user can't choose, a check mark on a `checked` item, a dimmed item that can't be chosen when `enabled` is false; the answer's `text` is the chosen item's `id`. `menu_item(id, label)`, `menu_separator()` and `menu_heading(label)` build entries, and `popup_line(p) str` is the line `run` sends. An entry whose `key` is a shortcut (std.app.50) also carries `"key":S`, shown beside its label. *(ADR 0932, ADR 1621, ADR 1665)*

**std.app.19** — `Op.Shade(x, y, w, h, color, alpha float)` fills a rectangle with opacity `alpha` (0 to 1, clamped) over what is drawn. A host skips an op it doesn't know. *(ADR 0933)*

**std.app.20** — A host sends `keyup` (a canvas's `id`, `text`, modifiers) when a key is released, and `key` carries `repeat` (auto-repeat) and `code` (the platform key code, `Event.code`). A program that does not read them is unaffected; a host may omit both. *(ADR 0956)*

**std.app.21** — `trait App` has `lines(mut self) List[str]` (default empty).
After each `update`, `run` sends every returned line to the host unchanged and
the app's next call returns only new ones; it is how an app sends protocol
lines the tree cannot express, such as `surface` and `present`
(`std.gfx.6`). A host skips a line it doesn't know. *(ADR 0957)*

**std.app.22** — `trait App` has `pick(self) Picker?` (default `none`); `struct Picker` is `id`, `prompt`, `folders bool` (a folder, else a file), `start` (the folder to open in, `""` for the host's choice) and `types List[str]` (default empty: file extensions without the dot, in any case; empty allows every file). When it differs from the last one sent, `run` sends `{"v":1,"t":"pick","id":I,"prompt":P,"folders":F,"start":S}`, with `"types":[...]` added when a file chooser has types (lower-cased, without dots or repeats; `pick_line(k)` is that line). The host's file chooser then offers only files with one of those extensions. The host shows its native open dialog and answers `{"kind":"picked","id":I,"text":PATH}`, `text` empty if the user cancelled. A host with no native dialog answers `{"kind":"pick_error","id":I,"text":WHY}` at once, so an app can fall back to a text field. The app clears its `Picker` when it sees either event. *(ADR 0971, [ADR 1625](../decisions/1625-std-app-pick-types.md))*

**std.app.25** — `trait App` has `edge(self) bool` (default `false`). While
it is `true` (the `view` line carries `"edge":true`), a host shows no title
bar and lets the app draw up to the window's top edge, keeping its own
window controls, and `start` and every `resize` carry `inset_left` and
`inset_top` (floats, points): the room those controls take at the window's
top-left, `0` when the host draws none there. The app moves the window by
sending the line `{"v":1,"t":"drag"}` through `lines()` (std.app.21) on a
mouse-down in its own strip, and `{"v":1,"t":"zoom"}` on a double-click
there. A host that cannot hide its title bar keeps its decorations and
reports both insets as `0`, so a program must not depend on edge mode.
*(ADR 0981)*

**std.app.33** — While `edge` is `true` (std.app.25), `start` and every
`resize` also carry `inset_right` (float, points): the room the host's
window controls take at the window's top-right, `0` when it draws none
there. `Event.inset_right` is `0.0` for every other kind and when the host
omits it. A host with its controls on the right (Windows, Linux) reports
`inset_right` and an `inset_left` of `0`; the macOS host reports
`inset_left` and `0`. An app keeps its strip between `inset_left` and
`width - inset_right`. *(ADR 1033, amends ADR 0981)*

**std.app.26** — An app puts text on the system clipboard by sending the
line `{"v":1,"t":"clipboard","text":T}` through `lines()` (std.app.21);
`app.clipboard(text)` is that line. The host copies `T` exactly as given
(UTF-8, no newline conversion). A host that cannot write the clipboard
ignores the line, as any unknown line, so a program must not depend on it.
*(ADR 0982)*

**std.app.27** — A host sends `down` when a mouse button is pressed in a
canvas and `up` when it is released, each with the canvas's `id`, `x`, `y`,
`text` (the button, as `click`), the modifiers and `clicks` (std.app.17;
`0` on `up`); `click` is sent as before, after `down`. The press captures
the pointer: until the release, the same canvas gets `move` (whether or not
hover is on, std.app.16) and the one `up` that follows every `down`, even
when the pointer leaves the canvas or the window, with coordinates relative
to that canvas (so possibly negative or past its size). A host may omit
`down` and `up` (then it sends neither), so a program must not depend on
them. *(ADR 0983)*

**std.app.31** — `start` and every `resize` carry `screen_w` and `screen_h`
(floats, points: the main display's size) and `scale` (float: device pixels
per point, `2` on a Retina display). The size is that of the display a host
draws on by default (macOS `NSScreen.main`, Linux the primary GDK monitor,
Windows the primary screen); `scale` is that of the display the window is on,
and every canvas sends `resize` again, with the new `scale`, when the window
goes to a display with another one. A headless event has all three `0`, and
`app.event_from_json` reads them like any member. A host that cannot tell
reports `0`, so a program must treat `scale == 0` as `1`. *(ADR 1017)*

**std.app.23** — A host sends `paste` (a canvas's `id`, `text` is the system
clipboard's text) when the paste key (Command-V on macOS, Control-V
elsewhere) is pressed in a canvas, instead of the `key` event for it; a
host whose clipboard it cannot read sends the `key` event as before, so a
program must not depend on `paste`. *(ADR 0978)*

**std.app.24** — `trait App` has `shown(self) Node` (default `view`). An attached
agent's screen model and `input` ids (`attach.wire.4`, `attach.input.2`) are built
from `shown`, so an app that draws somewhere its tree doesn't show, as a
`std.gfx` game does, can say what is on screen. *(ADR 0979)*

**std.app.28** — `Measure.font` and `Str.font` may be a CSS `font-family`
list: family names separated by commas, each optionally quoted. The host
measures and draws the text in the first family of the list that is
installed (matched without regard to case); when none is, in the list's
first generic family (`serif` is `serif`; `monospace` and `ui-monospace`
are `mono`; `sans-serif`, `system-ui` and `ui-sans-serif` are `sans`), and
with no generic either, in `sans`. All three hosts choose this way. The
`measured` event may carry `"fonts":F`, each run's chosen family in the same
order, joined by commas (a host that does not say omits it); `Event` has
`fonts` and `trait App` has `fonts_used(mut self, runs List[Measure], used List[str])`
(default does nothing), called after `measured` when the host said.
`family_list(font) List[str]` is the list's families, unquoted and in order,
and `generic_of(font) str` the face the list falls back to. *(ADR 1005)*

**std.app.30** — A host sends `appearance` (`text` is `dark` or `light`) once right after `start`, and again whenever the system's dark or light setting changes. An app may answer with a new view, as for any event. A host that cannot read the setting sends none, so a program must not depend on it and keeps a default theme. *(ADR 1008)*

**std.app.32** — Three ops draw anti-aliased vector shapes, in points, colors
`0xRRGGBB`. `Round(x, y, w, h, r, color, alpha, stroke float)` is a rounded
rectangle: `r` is clamped to 0 up to half the shorter side (so a circle is
`r = w / 2`), `stroke` 0 fills it and `stroke` above 0 outlines it with that
width, centred on its edge; `alpha` (0 to 1, clamped) is its opacity.
`Poly(points, color, alpha)` fills the polygon through `points`
(`x0, y0, x1, y1, ...`) with the non-zero winding rule; fewer than 3 points
draw nothing and a trailing odd value is ignored. `Line(points, color, width)`
strokes an open polyline with round caps and round joins; fewer than 2 points
draw nothing, and a `width` of 0 or less is 1. A host draws all three
with its platform's anti-aliasing at device resolution, and the display list
(the `view` JSON and `outline`) is the same on every host. A host that does not
know an op skips it (std.app.19). `app.outline` prints
`round X,Y WxH rR COLOR ALPHA STROKE`, `poly N COLOR ALPHA` and
`line N COLOR WIDTH` (`N` is the point count), and `std.screen` shows `Round`
and `Poly` as a `box` and `Line` as a `line` over their bounding boxes
(std.screen.12). *(ADR 1032)*

**std.app.34** — A `Str` at `y` is drawn with the ascent-to-descent box of its
glyphs centred in the line box whose top is `y` and whose height is the host
font's natural line height at that size, on every host. `start` and every
`resize` carry `sans_line` (float, points, whole): the natural line height of
`sans` at size 13, as `cell_h` is for `mono`, so an app centres text in a row of
height `h` at `y + (h - sans_line * size / 13) / 2` with no per-platform
constant; `0` when the host does not say, and an app then uses its own
constant. `event(kind)` makes it `0`. *(ADR 1034)*

**std.app.35** — `trait App` has `size(self) WindowSize?` (default `none`);
`struct WindowSize` is `w` and `h` (ints, points). When it is `some`, the
`view` line carries `"size":{"w":W,"h":H}`. A host reads it from the first
`view` line only and opens its window at that size (clamped to its minimum
and to the screen); later lines never resize the window. The environment
variable `AIL_APP_SIZE=WxH` overrides it. A host that cannot size its window
ignores the field. *(ADR 1405)*

**std.app.55** — `trait App` has `min_size(self) WindowSize?` (default `none`).
When it is `some`, the `view` line carries `"min":{"w":W,"h":H}`, and the
window cannot be made smaller than that many points (held to what the screen
has room for, and never below the host's own minimum). A window that is smaller
grows. *(ADR 1735)*

**std.app.56** — `trait App` has `fullscreen(self) bool` (default `false`).
While it is `true`, `view` lines carry `"fullscreen":true`, and the window
covers its whole screen, with no title bar. A host acts when the value changes,
so a player who leaves full screen by the system's own means stays out until
the app asks again. The app binds its own keys for it. *(ADR 1735)*

**std.app.57** — `trait App` has `background(self) int?` (default `none`), a
color `0xRRGGBB`. When it is `some(c)`, `view` lines carry `"background":c`
(its low 24 bits), and `c` is what the window shows wherever nothing is drawn:
before the first picture, in the room it gains while it grows or goes in or out
of full screen, under a canvas with no `Fill`, around the controls, and in a 3-D
view that has no picture yet. The host's controls and labels take their light or
dark form to be read on it. A canvas's first `Fill` still covers that canvas.
With `none` the host decides, as if the method were not there. It may change at
any time; a host may build its controls anew then, so it is not for fading.
*(ADR 1894)*

**std.app.36** — `Op.StrSpaced(x, y, text, font, size, fg, bold, italic,
underline, spacing)` is `Str` with `spacing` (float, points, may be negative)
added after each grapheme (CSS `letter-spacing`). The host lays the run out as
one, so shaping and kerning inside the run hold; `spacing` 0 is `Str`. On the
wire the op is `{"kind":"Str", ..., "spacing":S}`, so a host that does not
know the member draws the text unspaced. *(ADR 1421)*

**std.app.37** — `Op.ClipRound(x, y, w, h, tl, tr, br, bl)` is `Clip` with a
circular radius at each corner, clockwise from the top left (points, at least
0; a negative one counts as 0). When two radii on one side sum to more than
that side, all four are scaled down together by the smallest factor that
fits (as CSS does). `Unclip` ends it like any `Clip`. On the wire the op is
`{"kind":"Clip", ..., "radii":[TL,TR,BR,BL]}`, so a host that does not know
the member clips to the rectangle and the `Unclip` still balances. *(ADR 1421)*

**std.app.39** — `Op.StrStyled(x, y, text, font, size, fg, italic, underline,
spacing, weight, variations)` is `StrSpaced` with a CSS numeric `weight`
(int, 1 to 1000; the host clamps it) in place of `bold`, and `variations`, CSS
`font-variation-settings` text (`"wdth" 25, "ROND" 0`; empty for none). A
variable font (`web:ID`) is drawn at that instance: each axis the text names is
set, every other axis keeps the face's default, and `wght` follows `weight`
unless the text sets it. `struct Measure` has the same two fields, `weight`
(default 0: `bold` decides, 700 or 400) and `variations` (default empty), and
the host measures in the instance the same `StrStyled` is drawn in, so the
measured and the drawn width agree. On the wire the op is `{"kind":"Str", ...,
"bold":WEIGHT>=600, "weight":W, "variations":"..."}`, so a host that does not
know the members draws regular or bold. The Linux host uses Pango's weight and
variations; the macOS host the font descriptor's weight and variation
attributes; the Windows host (GDI+) has neither, so it draws and measures
regular or bold and ignores `variations`. *(ADR 1440, kksimp/ail#1984)*

**std.app.40** — `EventKind.Presented` (`presented` on the wire) tells the app
that the host has drawn the frame of a `view` line. `Event.frame` is the
number of that line (the first the host receives is 1); `view` lines that
arrive before one frame is drawn share one event, which carries the last
number. `Event.at` is the host's monotonic clock in milliseconds when the frame
was drawn, so the difference of two is a duration on that host. It is not an
answer to anything: the host sends it after each `view` line, and `update`
that changes nothing sends no new line and so gets no event. The headless
`script` never sends it. *(ADR 1440, kksimp/ail#1976)*

**std.app.41** — `Op.Cursor(x, y, w, h, shape)` sets the pointer's shape
over a rectangle of the canvas. `shape` is a CSS `cursor` name: `default`,
`text`, `pointer`, `crosshair`, `move`, `grab`, `grabbing`, `not-allowed`,
`col-resize`, `row-resize`, `ew-resize`, `ns-resize`, `help` or `wait`; a host
shows the nearest shape it has and the arrow for a name it does not know. The
op draws nothing. Where two `Cursor` rectangles overlap, the later op wins;
outside every one the pointer is the arrow. The host updates the pointer when
it moves and when a new `view` line changes the ops under it, with no event
to the program. `outline` prints `cursor X,Y WxH SHAPE`. A host that does not
know the op skips it (std.app.19). *(ADR 1629)*

**std.app.42** — `Op.Tip(x, y, w, h, text)` gives a rectangle of the canvas a
tooltip: when the pointer rests there the host shows `text` the way it shows
its own controls' tooltips, and hides it when the pointer leaves the
rectangle. The op draws nothing; where two `Tip` rectangles overlap, the later
op wins. `outline` prints `tip X,Y WxH "TEXT"`. A host that does not know the
op skips it (std.app.19). *(ADR 1629)*

**std.app.43** — `Op.StrFeatures(x, y, text, font, size, fg, italic,
underline, spacing, weight, variations, features)` is `StrStyled` with
`features`, CSS `font-feature-settings` text: comma-separated OpenType tags in
quotes, each optionally followed by a value or `on`/`off` (`"tnum" 1, "liga"
0`; a bare tag is 1; empty for none). The host turns those features of the
face on or off for the run, so `"tnum"` gives digits of one width.
`struct Measure` has `features` (default empty), and the host measures in the
same features, so measured and drawn widths agree; a `measure` run carries
`features` only when it is not empty. On the wire the op is `{"kind":"Str",
..., "features":"..."}`, so a host that does not know the member draws the
face's default features. The Linux host passes the text to Pango
(`pango_attr_font_features_new`), the macOS host sets Core Text feature
settings by tag; the Windows host (GDI+) has no OpenType features and ignores
it. `outline` prints the `StrStyled` line followed by `features "TEXT"`.
*(ADR 1630)*

**std.app.44** — `Op.Caret(x, y, h)` says where the canvas's text caret is: a
caret `h` points high with its top at `(x, y)`. It draws nothing; it makes the
canvas a text field. While a canvas's ops hold a `Caret` (the last one
counts), the host sends that canvas's keys through the platform's input
methods (macOS `interpretKeyEvents` with `NSTextInputClient`, GTK
`GtkIMContext`, Windows IMM) and opens their windows (candidates, the emoji
picker) by the caret. Text they commit (a composed word, a dead-key or
press-and-hold accent, an emoji, dictated words, plain typing) arrives as one
`key` event per grapheme (std.ui.7), with the modifiers of the key that
committed it, if any; keys they do not use arrive as before. When an input
method replaces graphemes this canvas just committed (macOS press-and-hold),
the host sends one `backspace` key per grapheme first. While text is being
composed and not yet committed the host sends `compose` (the canvas's `id`,
`text` the composed text, `x` the caret's place in it in characters), and
`compose` with empty `text` when the composition ends; the app draws it at its
caret, usually underlined. A host whose input methods draw the composition
themselves (Windows) sends no `compose`. A canvas with no `Caret` gets its keys
as before, so games keep key repeat and see no input method. `outline` prints
`caret X,Y hH`. *(ADR 1631)*

**std.app.45** — An app posts a system notification by sending the line
`{"v":1,"t":"notify","title":T,"body":B}` through `lines()` (std.app.21);
`app.notify(title, body)` is that line. The host shows it the platform's way,
while another app is in front and while the app itself is: `UNUserNotificationCenter` on macOS (only
when the host runs from its `.app` bundle; otherwise it beeps), `notify-send`
on Linux, a tray balloon on Windows. `{"v":1,"t":"notify_ask"}`
(`app.notify_ask()`) asks the system for permission to notify; a host whose
system needs none ignores it. `start` carries `"notify":true` when the host can
post notifications (`Event.notify`, `false` for every other kind and from a host
that omits it), so an app can disable its own "Allow Notifications" control. A
host that cannot notify ignores both lines. *([ADR 1642](../decisions/1642-std-app-notify.md))*

**std.app.46** — `EventKind.Open` (`open` on the wire) is a file the system
asks the app to open (or one dropped on the window, std.app.51): `text` is its absolute path, one event per file. On macOS
the host sends it for Finder's open-document requests (a double-click on a
document type the app's bundle claims, a drop on its Dock icon, `open -a`). An
`open` that comes before the first event waits for it, so `start` still comes
first. To get them the app is a bundle whose `CFBundleExecutable` is the host
itself, in **launcher mode**: the bundle's `Info.plist` names the program in
`AILProgram` (a path relative to `Contents/MacOS`), its arguments in
`AILProgramArguments` and, optionally, a file under the home folder for its
standard error in `AILProgramLog`; `AILSettingsMenu` (true) adds Settings… (⌘,) to
the application menu, which sends the app the `key` event of ⌘,. Started by the system (its standard input
is not a pipe), the host starts the program with `AIL_APP_HOST` set to the
relay `ail-app-relay` beside it, `AIL_APP_RELAY` to a socket only the user
can reach and `AIL_APP_BUNDLE` to the bundle's path; `run` starts the relay as its host, and the relay carries the lines
of std.app.6-8 unchanged. So the Dock icon, the application menu's name, the
document events and the microphone prompt belong to the bundle. A host a
program starts itself behaves as before, and other hosts send no `open`.
*(ADR 1644)*

**std.app.47** — `app.open_url(target)` is the line
`{"v":1,"t":"open","url":T}`: the host opens `T` as the system does, a URL in its
default app (browser, mail) and a path (starting with `/`, or a drive on Windows) in
the file's default app. The macOS host uses `NSWorkspace.open`, Linux
`g_app_info_launch_default_for_uri`, Windows the shell. *(ADR 1649)*

**std.app.48** — `app.reveal(path)` is the line `{"v":1,"t":"reveal","path":P}`:
the host shows `P` selected in the file manager (Finder; Explorer; on Linux
`org.freedesktop.FileManager1.ShowItems`, else its folder opened). *(ADR 1649)*

**std.app.49** — `app.keep_awake(on, reason)` is the line
`{"v":1,"t":"awake","on":B,"reason":R}`: while on, the host keeps the computer from idle
sleep (the display may still sleep), as one activity however often it is sent; off ends
it, and so does the host ending. macOS `beginActivity(.idleSystemSleepDisabled)`, Linux a
logind `sleep:idle` inhibitor, Windows `SetThreadExecutionState`. Like every line a host
does not support, it is ignored where it cannot be done. *(ADR 1649)*

**std.app.50** — `trait App` has `menu_bar(self) List[BarMenu]` (default empty): the
window's native menu bar, left to right. `BarMenu` is `title` and `entries List[MenuEntry]`
(std.app.18); `bar_menu(title, entries)` builds one and `menu_command(id, label, key)` an item
with a shortcut. A choice, by click or by shortcut, comes back as
`{"kind":"popup","id":"menubar","text":ID}` with the entry's `id`; nothing is sent when a menu
closes with no choice. `app.MENU_BAR` is `"menubar"`: the id is reserved, so no canvas may have
it. `run` sends `{"v":1,"t":"menus","menus":[{"title":T,"entries":[...]},...]}`
(`menus_line(menus) str`) before the first `view` when the bar is not empty, and again whole each
time `menu_bar()` returns something else, an empty list to take the bar away.

- **Shortcuts.** `MenuEntry.key` is modifiers and a key: `cmd+s`, `cmd+shift+p`, `alt+up`, `f5`.
  `cmd` is Command on macOS and Control on Linux and Windows; `ctrl` is Control everywhere. The
  key is one character or a name of `std.ui.7`. `menu_shortcut(key) str` is the form on the wire:
  lower case, modifiers in the order `cmd`, `ctrl`, `alt`, `shift`; it is `""`, and the entry then
  has no shortcut, for an unknown key and for a key other than `f1` to `f12` with none of `cmd`,
  `ctrl` and `alt`. The shortcut of an enabled entry does not also arrive as `key` or `paste`; that
  of a disabled one does.
- **Text fields.** While a `Field` is being edited, entries whose shortcut is `cmd+x`, `cmd+c`,
  `cmd+v` or `cmd+a` cut, copy, paste and select all in the field, and the app gets no event.
- **macOS.** The screen's menu bar: the application menu (About, Services, Hide, Quit), the
  app's menus, and a standard Edit and Window menu unless the app has one of that title. A
  shortcut the app uses is the app's: the standard item with it goes without one.
- **Linux and Windows.** A bar at the top of the window, above the view (`GtkMenuBar`,
  `MenuStrip`), coloured to match it on Windows. In edge mode (std.app.25) the app owns the
  window's top, so the bar is not shown; its shortcuts still work, and the app can draw the titles
  and show a menu's entries with `popup` (std.app.18).
- **`menu_bar`.** `start` and `resize` carry `"menu_bar":B` (`Event.menu_bar`, `false` when
  omitted): whether the host shows the bar natively now. It is `true` on macOS, and on Linux and
  Windows outside edge mode.

`menu_chosen(id) Event` is a choice, for tests.
*([ADR 1665](../decisions/1665-std-app-menu-bar-and-file-drop.md))*

**std.app.51** — `trait App` has `drops(self) bool` (default `false`). While it is `true` the
`view` line carries `"drops":true` and files dragged onto the window can be dropped; the pointer
shows a copy. Each dropped file, in order, comes as `open` (std.app.46):
`{"kind":"open","id":I,"text":PATH,"x":X,"y":Y}`, `I` the canvas under the pointer and `X`, `Y` the
point in it; outside every canvas `I` is `""` and the point 0, 0. A folder is one path, and
something dragged that is no file on this computer gives no event. The drop brings the window to
the front. While `drops` is `false` the window refuses files. `dropped(id, path, x, y) Event` is one,
for tests. *([ADR 1665](../decisions/1665-std-app-menu-bar-and-file-drop.md))*

**std.app.52** — `trait App` has `tick_ms(self) int` (default `0`). While it is above 0, `run`
gives `update` a `tick` event every that many milliseconds, with `dx` the seconds since the last one
(since ticks began, for the first), so an animation moves by `dx` and not by a count of ticks. `run`
reads `tick_ms` after each `update`: a change starts, retimes or stops the ticks, and 0 or less means
none. The host has no part in it.

- Ticks keep a steady beat. Those missed while the app was busy are skipped, never sent in a burst;
  the next `dx` covers them.
- After a tick, events that already wait go first, so an app whose `update` takes longer than its
  interval still hears its window.
- `at` is the program's monotonic clock (std.time.3) in milliseconds.
- For drawing in step with the screen, use `vsync` (std.gfx.8) instead.

`tick(seconds) Event` is one, for `script` and tests, which run no timer.
*([ADR 1690](../decisions/1690-std-app-tick.md))*

**std.app.53** — A new version of std may add variants to `EventKind`, so a
`match` on one ends with a `_` arm: `_` there never warns, and it may follow arms
for every variant. A `match` without `_` still builds and warns, with the arm as
its fix (`expr.match.3`). *(ADR 1666)*

**std.app.54** — `run` keeps up with events that come faster than the view can be built.

- While more events wait after an `update`, `run` handles them before it builds the view, and
  still builds one at least every 16 ms. What `update` asks for (`measures`, `lines`, `popup`,
  `pick`, `menu_bar`) is done after each event, as before.
- A run of waiting `move` events with the same `id`, `text` and modifiers reaches `update` as one,
  the last. A run of `scroll` events likewise, its `dx` and `dy` added up. Another event between
  two of them ends the run, so the order of events stays.
- A view equal to the last one is not written out again (std.app.9).

`trait App` has `every_move(self) bool` (default `false`). While it is `true`, no `move` events
are joined, so an app that draws along the pointer's path gets every one the host sends, however
far behind it is. `script` and `step` join nothing. *([ADR 1700](../decisions/1700-std-app-event-backlog.md))*

**std.app.58** — `trait App` has `hold_pointer(self) bool` (default `false`). While it is
`true` the host holds and hides the pointer, for a camera the mouse turns.

- A held pointer's movement comes as `move` events with `dx` and `dy` in points, with no limit;
  `x` and `y` stay at the place it was taken, or the canvas's middle when it was elsewhere.
- It is taken over the first canvas when the app starts asking (at a window's opening, once the
  window has the keyboard). The window losing the keyboard lets it go, so a program cannot keep
  it; the next press on a canvas takes it again.
- A run of `move` events joined by std.app.54 has its `dx` and `dy` added up.
- A host that cannot hold the pointer (the Linux host on Wayland) leaves it free, and its `move`
  events have no `dx` or `dy`.

*(ADR 1923)*

**std.app.59** — `trait App` has `pads(self) bool` (default `false`). While it is `true`
the host reads gamepads about 60 times a second, with or without a `std.gfx` surface, and
sends `pad` events as std.gfx.11 and std.gfx.17 say; `gfx.next_input` makes `Input.pads`
of them. A program rumbles a pad by giving `host.rumble_line` among its `lines`. A Linux
host that may open no input device says on standard error, once, how to be let in. A host
built before this ignores the flag. *(ADR 1924)*

## Examples

```ail rules=std.app.52
use std.app

struct Fade
    alpha float

impl app.App for Fade
    fn update(mut self, ev app.Event)
        if ev.kind == app.EventKind.Tick
            alpha += ev.dx * 2.0

    fn view(self) app.Node
        app.label("alpha {alpha}")

    fn tick_ms(self) int
        if alpha < 1.0 then 16 else 0

fn main()
    mut f := Fade(alpha: 0.0)
    print(app.script(mut f, [app.tick(0.25)])[0])
    assert_eq(f.tick_ms(), 16)
    f.update(app.tick(0.25))
    assert_eq(f.tick_ms(), 0)
```

```ail rules=std.app.1,std.app.2,std.app.4,std.app.5,std.app.6,std.app.11
use std.app

struct Counter
    n int

impl app.App for Counter
    fn update(mut self, ev app.Event)
        if ev.kind == Press and ev.id == "up"
            n += 1

    fn view(self) app.Node
        app.column([app.label("count {n}"), app.button("up", "Up")])

fn main()
    mut c := Counter(n: 0)
    screens := app.script(mut c, [app.press("up"), app.press("up")])
    print(screens[1])
```

```ail rules=std.app.3,std.app.7,std.app.8
use std.app

struct Pad
    clicks int

impl app.App for Pad
    fn update(mut self, ev app.Event)
        if ev.kind == Click
            clicks += 1

    fn view(self) app.Node
        app.canvas("pad", 0.0, 0.0, [app.draw_rect(0.0, 0.0, 20.0, 20.0, 0xff0000), app.draw_text(4.0, 4.0, "{clicks}", 0xffffff)])

    fn title(self) str
        "Pad"

fn main()
    mut p := Pad(clicks: 0)
    ev := app.event_from_json(parse_json("\{\"kind\":\"click\",\"id\":\"pad\",\"x\":3}") else Json.Null)
    p.update(ev)
    print(ev.x)
    print(app.frame(p).starts_with("\{\"v\":1,\"t\":\"view\",\"title\":\"Pad\""))
    print(app.outline(p.view()))
```

```ail rules=std.app.21
use std.app

struct Sender
    queue List[str]

impl app.App for Sender
    fn update(mut self, ev app.Event)
        queue.push("\{\"v\":1,\"t\":\"present\"}")

    fn view(self) app.Node
        app.label("sender")

    fn lines(mut self) List[str]
        sent := queue
        queue = []
        sent

fn main()
    mut s := Sender(queue: [])
    s.update(app.event(Start))
    print(s.lines().len())
    print(s.lines().len())
```

```ail rules=std.app.25
use std.app

## A tab strip that starts right of the window controls and moves the window.
struct Strip
    left float
    queue List[str]

impl app.App for Strip
    fn update(mut self, ev app.Event)
        if ev.kind == Start or ev.kind == Resize
            left = ev.inset_left
        elif ev.kind == Click and ev.x >= left
            queue.push(if ev.clicks == 2 then "\{\"v\":1,\"t\":\"zoom\"}" else "\{\"v\":1,\"t\":\"drag\"}")

    fn view(self) app.Node
        app.canvas("strip", 0.0, 0.0, [app.draw_rect(left, 0.0, 200.0, 40.0, 0x35363a)])

    fn edge(self) bool
        true

    fn lines(mut self) List[str]
        sent := queue
        queue = []
        sent

fn main()
    mut s := Strip(left: 0.0, queue: [])
    mut start := app.event(Start)
    start.inset_left = 78.0
    start.inset_top = 28.0
    s.update(start)
    print(app.frame(s).contains("\"edge\":true"))
    mut c := app.event(Click)
    c.x = 100.0
    c.clicks = 1
    s.update(c)
    print(s.lines())
    print(app.outline(s.view()))
```

```ail rules=std.app.31
use std.app

## A page's `screen` and `devicePixelRatio`, from the display the host reports.
struct Page
    w float
    h float
    ratio float

impl app.App for Page
    fn update(mut self, ev app.Event)
        if ev.kind == Start or ev.kind == Resize
            w = ev.screen_w
            h = ev.screen_h
            ratio = if ev.scale == 0.0 then 1.0 else ev.scale

    fn view(self) app.Node
        app.label("{w}x{h} @{ratio}")

fn main()
    mut p := Page(w: 0.0, h: 0.0, ratio: 1.0)
    mut start := app.event(Start)
    start.screen_w = 1512.0
    start.screen_h = 982.0
    start.scale = 2.0
    print(app.step(mut p, start))
```

```ail rules=std.app.30
use std.app

## A view that follows the system theme: `appearance` picks the background.
struct Themed
    dark bool

impl app.App for Themed
    fn update(mut self, ev app.Event)
        if ev.kind == app.EventKind.Appearance
            dark = ev.text == "dark"

    fn view(self) app.Node
        bg := if dark then 0x1f1f1f else 0xffffff
        app.canvas("c", 0.0, 0.0, [app.draw_rect(0.0, 0.0, 10.0, 10.0, bg)])

fn main()
    mut t := Themed(dark: false)
    mut ev := app.event(app.EventKind.Appearance)
    ev.text = "dark"
    print(app.step(mut t, ev))
    ev.text = "light"
    print(app.step(mut t, ev))
```

```ail rules=std.app.50,std.app.51
use std.app

struct Editor
    dirty bool
    log List[str]

impl app.App for Editor
    fn update(mut self, ev app.Event)
        if ev.kind == app.EventKind.Popup and ev.id == app.MENU_BAR
            log.push(ev.text)
        if ev.kind == app.EventKind.Open
            log.push("open {ev.text}")

    fn view(self) app.Node
        app.canvas("edit", 0.0, 0.0, [])

    fn menu_bar(self) List[app.BarMenu]
        mut save := app.menu_command("save", "Save", "cmd+s")
        save.enabled = dirty
        [app.bar_menu("File", [save, app.menu_separator(), app.menu_item("close", "Close")])]

    fn drops(self) bool
        true

fn main()
    mut e := Editor(dirty: true, log: [])
    e.update(app.menu_chosen("save"))
    e.update(app.dropped("edit", "/tmp/a.txt", 5.0, 6.0))
    assert_eq(e.log.join(","), "save,open /tmp/a.txt")
    assert(app.frame(e).contains("\"drops\":true"))
    assert(app.menus_line(e.menu_bar()).contains("\"key\":\"cmd+s\""))
    assert_eq(app.menu_shortcut("Shift+Cmd+P"), "cmd+shift+p")
    assert_eq(app.menu_shortcut("s"), "")
```

```ail rules=std.app.33
use std.app

## A tab strip that stops left of the window controls on the right.
struct Tabs
    room float

impl app.App for Tabs
    fn update(mut self, ev app.Event)
        if ev.kind == Start or ev.kind == Resize
            room = ev.dx - ev.inset_right

    fn view(self) app.Node
        app.canvas("tabs", 0.0, 0.0, [app.draw_rect(0.0, 0.0, room, 32.0, 0x202124)])

    fn edge(self) bool
        true

fn main()
    mut t := Tabs(room: 0.0)
    mut r := app.event(Resize)
    r.dx = 1000.0
    r.inset_right = 138.0
    r.inset_top = 32.0
    t.update(r)
    print(app.outline(t.view()))
    j := parse_json("\{\"kind\":\"resize\",\"dx\":900,\"inset_right\":138}") else Json.Null
    print(app.event_from_json(j).inset_right)
    print(app.event(Start).inset_right)
```

```ail rules=std.app.27
use std.app

## A canvas that selects a span: the press starts it, moves stretch it, the
## release ends it.
struct Select
    from float
    to float
    held bool

impl app.App for Select
    fn update(mut self, ev app.Event)
        if ev.kind == Down
            from = ev.x
            to = ev.x
            held = true
        elif ev.kind == Move and held
            to = ev.x
        elif ev.kind == Up
            held = false

    fn view(self) app.Node
        app.canvas("s", 0.0, 0.0, [app.draw_rect(from.min(to), 0.0, (to - from).abs(), 20.0, 0x8ab4f8)])

fn main()
    mut s := Select(from: 0.0, to: 0.0, held: false)
    mut d := app.event(Down)
    d.id = "s"
    d.x = 10.0
    d.text = "left"
    s.update(d)
    mut m := app.event(Move)
    m.id = "s"
    m.x = 50.0
    s.update(m)
    mut u := app.event(Up)
    u.id = "s"
    u.x = 50.0
    s.update(u)
    print((s.from, s.to, s.held))
```

```ail rules=std.app.28
use std.app

## A page's heading font: the host draws it in Georgia when that is
## installed, else in its serif face.
fn main()
    heading := "\"Nope Display 9z\", Georgia, serif"
    print(app.family_list(heading).join("|"))
    print(app.generic_of(heading))
    print(app.generic_of("ui-monospace, Menlo"))
    print(app.generic_of("Inter"))
```

```ail rules=std.app.34
use std.app

## A row label centred by the host's `sans` line height.
struct Row
    line float
    top float

impl app.App for Row
    fn update(mut self, ev app.Event)
        if ev.kind == Start or ev.kind == Resize
            line = ev.sans_line
            top = (32.0 - (if line > 0.0 then line else 16.0)) / 2.0

    fn view(self) app.Node
        app.canvas("row", 0.0, 0.0, [app.draw_text(8.0, top, "Tab", 0xffffff)])

fn main()
    mut r := Row(line: 0.0, top: 0.0)
    r.update(app.event(Start))
    print(r.top)
    j := parse_json("\{\"kind\":\"resize\",\"sans_line\":18}") else Json.Null
    r.update(app.event_from_json(j))
    print(r.top)
```

```ail rules=std.app.36,std.app.37
use std.app

fn main()
    spaced := app.Op.StrSpaced(x: 4.0, y: 4.0, text: "ail", font: "sans", size: 13.0, fg: 0, bold: false, italic: false, underline: false, spacing: 1.5)
    clip := app.Op.ClipRound(x: 0.0, y: 0.0, w: 100.0, h: 40.0, tl: 8.0, tr: 8.0, br: 0.0, bl: 0.0)
    print(spaced.to_json().to_text().contains("\"kind\":\"Str\""))
    print(spaced.to_json().to_text().contains("\"spacing\":1.5"))
    print(clip.to_json().to_text().contains("\"radii\":[8,8,0,0]"))
    print(app.outline(app.canvas("c", 0.0, 0.0, [clip, spaced, app.Op.Unclip])))
```

```ail rules=std.app.39,std.app.40
use std.app

fn main()
    styled := app.Op.StrStyled(x: 4.0, y: 4.0, text: "Try", font: "web:marquee", size: 24.0, fg: 0, italic: false, underline: false, spacing: 0.0, weight: 600, variations: "\"wdth\" 25, \"ROND\" 0")
    text := styled.to_json().to_text()
    print(text.contains("\"kind\":\"Str\""))
    print(text.contains("\"bold\":true"))
    print(text.contains("\"weight\":600"))
    print(text.contains("\"variations\":\"\\\"wdth\\\" 25, \\\"ROND\\\" 0\""))
    m := app.Measure(text: "Try", font: "web:marquee", size: 24.0, bold: false, italic: false, weight: 600, variations: "\"wdth\" 25")
    print(m.weight)
    print(m.variations)
    plain := app.Measure(text: "Try", font: "sans", size: 12.0, bold: true, italic: false)
    print(plain.weight)
    print(app.kind_name(app.kind_of("presented")))
    ev := app.event_from_json(parse_json("\{\"kind\":\"presented\",\"frame\":3,\"at\":1234.5}") else Json.Null)
    print(ev.frame)
    print(ev.at)
```

```ail rules=std.app.35
use std.app

## An app that asks for a 640 by 400 window.
struct Sized
    n int

impl app.App for Sized
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        app.label("hi")

    fn size(self) app.WindowSize?
        app.WindowSize(w: 640, h: 400)

fn main()
    s := Sized(n: 0)
    line := app.frame(s)
    print(line.contains("\"size\":\{\"w\":640,\"h\":400}"))
```

```ail rules=std.app.26
use std.app

## A drawn field whose text Command-C (Control-C elsewhere) copies.
struct Field
    text str
    out List[str]

impl app.App for Field
    fn update(mut self, ev app.Event)
        if ev.kind == Key and ev.meta and ev.text == "c"
            out.push(app.clipboard(text))

    fn view(self) app.Node
        app.canvas("f", 0.0, 0.0, [app.draw_text(4.0, 4.0, text, 0xffffff)])

    fn lines(mut self) List[str]
        sent := out
        out = []
        sent

fn main()
    mut f := Field(text: "ail.dev", out: [])
    mut c := app.key("c")
    c.meta = true
    f.update(c)
    print(f.lines())
    print(f.lines())
```

```ail rules=std.app.23
use std.app

## A one-line drawn field: typed keys add characters, a paste adds its text.
struct Omnibox
    text str

impl app.App for Omnibox
    fn update(mut self, ev app.Event)
        if ev.kind == Paste
            text = "{text}{ev.text}"
        elif ev.kind == Key and ev.text.chars().len() == 1
            text = "{text}{ev.text}"

    fn view(self) app.Node
        app.canvas("f", 0.0, 0.0, [app.draw_text(4.0, 4.0, text, 0xffffff)])

fn main()
    mut f := Omnibox(text: "")
    f.update(app.key("a"))
    mut p := app.event(Paste)
    p.id = "f"
    p.text = "il.dev"
    f.update(p)
    print(f.text)
```

```ail rules=std.app.20
use std.app

struct Held
    keys int

impl app.App for Held
    fn update(mut self, ev app.Event)
        if ev.kind == Key
            keys += 1
        elif ev.kind == KeyUp
            keys -= 1

    fn view(self) app.Node
        app.label("held {keys}")

fn main()
    mut h := Held(keys: 0)
    mut up := app.event(KeyUp)
    up.text = "a"
    screens := app.script(mut h, [app.key("a"), up])
    print(screens[0])
    print(screens[1])
```

```ail norun rules=std.app.13
use std.app

struct Ruler
    widths Map[str, float]

impl app.App for Ruler
    fn update(mut self, ev app.Event)
        return

    fn view(self) app.Node
        Label("{widths.get("hello") else 0.0}")

    fn measures(self) List[app.Measure]
        if widths.contains("hello")
            return []
        [app.Measure(text: "hello", font: "sans", size: 13.0, bold: false, italic: false)]

    fn measured(mut self, runs List[app.Measure], ws List[float])
        widths[runs[0].text] = ws[0]

fn main()
    print(Ruler(widths: {}).measures().len())
```

```ail norun rules=std.app.9,std.app.10
use std.app

struct Hello
    name str

impl app.App for Hello
    fn update(mut self, ev app.Event)
        if ev.kind == Edit
            name = ev.text

    fn view(self) app.Node
        app.column([app.field("name", name, "your name"), app.label("Hello, {name}")])

fn main()
    mut h := Hello(name: "")
    app.run(mut h) else err
        print("no window: {err.kind}: {err.message}")
```

```ail rules=std.app.14
use std.app

fn main()
    ev := app.external("timer", "tick")
    print("{ev.kind} {ev.id} {ev.text}")
```

```ail tool=effects,--json,FILE expect="fn:main":["app" rules=std.app.12
use std.app

struct Quiet
    n int

impl app.App for Quiet
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        app.label("{n}")

fn main()
    mut q := Quiet(n: 0)
    app.run(mut q) else return
```

```ail rules=std.app.22
use std.app

struct Where
    path str
    asking bool

impl app.App for Where
    fn update(mut self, ev app.Event)
        if ev.kind == Press and ev.id == "choose"
            asking = true
        if ev.kind == Picked
            path = ev.text
            asking = false
        if ev.kind == PickError
            asking = false

    fn view(self) app.Node
        app.column([app.label("scan {path}"), app.button("choose", "Choose folder")])

    fn pick(self) app.Picker?
        if asking
            return app.Picker(id: "folder", prompt: "Folder to scan", folders: true, start: "")
        none

fn main()
    mut w := Where(path: "", asking: false)
    app.script(mut w, [app.press("choose")])
    print(w.pick() != none)
    mut done := app.event(Picked)
    done.id = "folder"
    done.text = "/tmp"
    app.script(mut w, [done])
    print("{w.path} {w.pick() != none}")
```

```ail rules=std.app.15,std.app.16,std.app.17,std.app.18,std.app.19
use std.app

struct Pad
    menu app.Popup?

impl app.App for Pad
    fn update(mut self, ev app.Event)
        if ev.kind == Click and ev.text == "right"
            menu = app.Popup(id: "pad", x: ev.x, y: ev.y, items: ["Reveal", "Trash"])
        if ev.kind == Popup
            menu = none

    fn view(self) app.Node
        app.canvas("pad", 0.0, 0.0, [app.Op.Shade(x: 0.0, y: 0.0, w: 4.0, h: 4.0, color: 0, alpha: 0.5)])

    fn hover(self) bool
        true

    fn popup(self) app.Popup?
        menu

fn main()
    ev := app.progress("scan", app.Progress(done: 3, total: 10, note: "a|b"))
    p := app.progress_of(ev) else app.Progress(done: -1, total: -1, note: "")
    print("{p.done}/{p.total} {p.note}")
    print(app.progress_of(app.external("scan", "other")) == none)
    mut pad := Pad(menu: none)
    print(app.outline(pad.view()))
    print(app.frame(pad).contains("\"hover\":true"))
    j := parse_json("\{\"kind\":\"click\",\"id\":\"pad\",\"text\":\"right\",\"clicks\":2}") else Json.Null
    c := app.event_from_json(j)
    print(c.clicks)
    pad.update(c)
    print(pad.popup() != none)
```

```ail rules=std.app.32
use std.app

fn main()
    ops := [
        app.Op.Round(x: 0.0, y: 0.0, w: 20.0, h: 20.0, r: 10.0, color: 0xff0000, alpha: 1.0, stroke: 0.0),
        app.Op.Poly(points: [0.0, 0.0, 10.0, 0.0, 5.0, 8.0], color: 0x00ff00, alpha: 0.5),
        app.Op.Line(points: [0.0, 0.0, 5.0, 5.0, 10.0, 0.0], color: 0, width: 2.0),
    ]
    print(app.outline(app.canvas("c", 20.0, 20.0, ops)))
```

```ail rules=std.app.3
use std.app

struct Face
    n int

impl app.App for Face
    fn update(mut self, ev app.Event)
        n += 1

    fn view(self) app.Node
        data := if n == 0 then "AAEAAAAA" else ""
        app.canvas("c", 0.0, 0.0, [app.Op.Font(id: "f", data: data), app.Op.Str(x: 0.0, y: 0.0, text: "Hi", font: "web:f", size: 20.0, fg: 0xffffff, bold: false, italic: false, underline: false)])

fn main()
    mut p := Face(n: 0)
    print(app.outline(p.view()))
```
