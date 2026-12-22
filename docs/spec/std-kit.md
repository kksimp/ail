# Standard library: `std.kit`

Chapter key: `std`

> **Status:** Drafted (ADR 1637). Written in AIL (`std/kit/*.ail`).

A widget kit drawn on `std.app` canvases, with the look of macOS 14's system
controls in light and dark. A screen draws a frame into a `Canvas` (ops for
the host and clickable hits), keeps one `Ui` (palette, measured text widths,
hover, press, a slider being dragged, the pop-up a picker opened) and passes
every host event to `Ui.handle`, which answers with what the user did. The
kit runs with no host: widgets draw to plain values, so screens are tested by
driving them with events. `std.kit` is the base; the widgets are its
submodules `controls`, `panels`, `list`, `scroll`, `menu`, `sheet`, `drag`,
`icons`, `chips`, `field` and `editor`, and `textedit` is the text model under
the last two. Each is imported by name (`use std.kit.controls`).

## The base: `std.kit`

**std.kit.1** — `Canvas` holds one frame: `ops` (std.app ops, later on top),
`hits` (`Hit`: an `id`, a rectangle and the `part`, `v`, `lo`, `hi`, `step` and
`items` a widget needs to answer it) and `miss` (text widths the frame
estimated). `Canvas.new()` is empty. Its drawing methods push one op each
(`fill`, `round`, `round_a`, `outline`, `outline_a`, `label`, `label_u`, `line`,
`poly`, `poly_a`, `clip`, `clip_round`, `unclip`, `cursor`, `tip`, `caret`);
`hit` adds a region, `hit_in` the part of one inside a viewport, and
`hit_at`, `at` and `rect_of` find the topmost region at a point or by id. *(ADR 1637)*

**std.kit.2** — `Palette` is the colors of one appearance (window, sidebar,
text, secondary, tertiary, separator, card, card line and the system
colors); `Palette.light()`, `Palette.dark()` and `Palette.for_appearance(name)`
give macOS's. `blend(c, bg, alpha)` is `c` over `bg`. `SANS`, `ROUNDED` and
`MONO` are CSS font lists and `BODY` to `TITLE` SwiftUI's text sizes on macOS;
`bezier`, `ease_out` and `ease_in_out` are SwiftUI's timing curves. *(ADR 1637)*

**std.kit.3** — `Ui.handle(ev, hits)` answers a host event with `Act`s: a hit
fires when the button is released over the hit it was pressed on (`Press`, or
`Toggle`, `Step`, `Pick` by the hit's `part`); a host that sends no `down`
fires on `click`; a `slider` hit sends `Value` while it is dragged and
`Value` with `done` on release (`slider_value`); a `popup` hit opens
`Ui.popup` over the event's canvas (`popup_of`: `-` a divider, `✓ ` a check
mark), `Ui.popup_for` is the widget it is for, and the host's answer is that
widget's `Pick` by index; `appearance` switches the palette; `move` and
`leave` keep `hover`. *(ADR 1637)*

**std.kit.4** — `Ui.text_w(c, text, size, weight)` is a width the host measured
(std.app.13), or an estimate whose key goes in `c.miss`; `Ui.measures(c)` are
the runs to ask for and `Ui.measured(runs, widths)` keeps the answers.
`Ui.line(size)` and `Ui.text_top(y, h, size)` place text of a size from the
host's `sans_line` (std.app.34). *(ADR 1637)*

## Widgets

**std.kit.5** — `std.kit.controls`: `button` (looks `Bordered`, `Prominent`,
`Filled`, `Borderless`, `Plain`, `Link`), `checkbox`, `switch`,
`toggle_button`, `slider`, `stepper`, `segmented`, `popup`, `progress_bar`,
`spinner` and `divider`, in four `ControlSize`s. Each draws at (x, y), adds
its hits and returns its frame; `*_size` give the frame before drawing; a
disabled control adds no hit. *(ADR 1637)*

**std.kit.6** — `std.kit.panels`: `card` (with `card_inner` and `card_around`),
`section_title`, `badge`, `badge_plain`, `group_box`, `shadow`,
`diagonal_gradient`, `cover_thumb`, `empty_hero` and `clock_string`.
`std.kit.icons`: `draw_icon(c, name, x, y, s, color)` draws a line icon in
an `s`-point square and is false, drawing nothing, for a name it does not
know. *(ADR 1637)*

**std.kit.7** — `std.kit.scroll`: `Scroll` keeps an offset clamped to
`max_y()`, follows the wheel and animates `scroll_to` over time (the app
passes `now` in ms and draws while `moving(now)`); `draw_scroller` is the
overlay scroller that fades after scrolling. `Stack.of(heights, spacing,
pad)` lays rows out lazily: `visible` and `index_at` give the rows in a
viewport. `std.kit.list`: `ListState` (`list_state(style)`, `Sidebar` or `Inset`)
lays rows and section headers out (`layout`), draws the chrome
(`draw_back`, `draw_front`), selects by click and arrow keys, and folds
sections. *(ADR 1637)*

**std.kit.8** — `std.kit.menu`: a `Menu` of items (`menu_item`,
`menu_checked`, `menu_disabled`, `menu_destructive`, `menu_heading`,
`menu_divider`) is shown as the host's native pop-up (`popup`) and answers
the chosen item's id (`chosen`). `std.kit.sheet`: a `Sheet` slides down
over the window and back over time and takes every click while open; an
`Alert` has a title, a message and buttons by `Role`, Escape is its cancel
and Return its default button. `std.kit.drag`: a `Drag` starts once the
pointer moves `min` points from the press (`moved`), gives `dx`, `dy` and a
`value` from its base, and `moved(xs, from, to)` reorders a list. *(ADR 1637)*

**std.kit.9** — `std.kit.chips`: `flow(sizes, width, spacing)` places boxes in
rows that wrap; `Chip` is a `Toggle` (a check when on, a plus when off) or
`Plain` capsule with an optional tooltip; `lay_out` and `ChipFlow.draw`
draw a flow of them with hits `ID:INDEX`. *(ADR 1637)*

## Text

**std.kit.10** — `std.kit.textedit`: a `Doc` is lines of grapheme clusters
(std.unicode) with a caret and an anchor (`Pos`, line and column in
graphemes); edits (`insert`, `backspace`, `delete_forward`, `set_text`)
keep the selection in step and group typing into undo steps (`undo`,
`redo`, `break_group`); moves go by grapheme, word (`word_left`,
`word_right`, `is_word`) and line. `wrap_line` wraps a line as AppKit does
(after the last space or hyphen that fits; a longer word breaks between
graphemes) into `Row`s that map columns to x (`x_of`, `col_at`). `Widths`
caches the host's measured runs and lists the ones to ask for.
`is_typed(name)` says whether a `key` event's text is a typed character: one
grapheme, not a named key, a control character or a macOS stand-in for a key
with no character (U+F700 to U+F7FF). *(ADR 1637)*

**std.kit.11** — `std.kit.field`: a `Field` (`new_field(id, text,
max_lines)`) is one line that scrolls across, or a box that grows to
`max_lines` rows then scrolls. `handle(ev, r, ui)` answers `FieldAct`:
`Changed`, `Submit` on Return, `Cancel` on Escape, `Next` on Tab, `Focus`
when a click gives or takes the focus; Shift- or Option-Return adds a line
in a box. It takes the macOS and Emacs keys, selects by drag and by double
and triple click, copies through the host (`take_lines`) and has a context
menu (`popup`), which opens over the canvas the click was in. `text_field` draws it in a rounded border with a focus ring.
A focused field draws a `Caret` op and the I-beam `Cursor` (std.app.41,
std.app.44), and draws `compose` text underlined at the caret. *(ADR 1637)*

**std.kit.12** — `std.kit.editor`: an `Editor` (`new_editor(id, text,
palette)`) is a plain-text editor filling its own canvas: monospaced text
wrapped as NSTextView wraps it, the keys and selection of `Field`, Home,
End and the page keys scroll without moving the caret, the clipboard
through the host, and input methods as `Field`. `set_gutter(w)` adds a
gutter `w` points wide and `set_marks(marks)` marks lines by index with a
`LineMark`: a label right-aligned in the gutter in same-width digits, a bar
beside the line and its wrapped rows, and a text color and weight. The app
calls `set_marks` again when the text changes. *(ADR 1637)*

## Examples

```ail rules=std.kit.1,std.kit.2,std.kit.3,std.kit.4,std.kit.5
use std.app
use std.kit
use std.kit.controls

fn main()
    mut ui := kit.Ui.new(false)
    mut c := kit.Canvas.new()
    r := controls.button(mut c, ui, kit.ControlSize.Regular, "go", 10.0, 10.0, "Go", controls.Look.Prominent)
    print(c.at(r.x + 2.0, r.y + 2.0))                 # go
    print(ui.measures(c).len() > 0)                   # true: "Go" is to measure
    mut down := app.event(app.EventKind.Down)
    down.x = 12.0
    down.y = 12.0
    down.text = "left"
    _ := ui.handle(down, c.hits)
    mut up := app.event(app.EventKind.Up)
    up.x = 12.0
    up.y = 12.0
    print(ui.handle(up, c.hits).len())                # 1: Press(id: "go")
    print(kit.blend(0xffffff, 0x000000, 0.5))         # 8421504
    print(kit.Palette.for_appearance("dark").dark)    # true
```

```ail rules=std.kit.6,std.kit.7,std.kit.8,std.kit.9
use std.kit
use std.kit.chips
use std.kit.drag
use std.kit.icons
use std.kit.list
use std.kit.menu
use std.kit.panels
use std.kit.scroll
use std.kit.sheet

fn main()
    ui := kit.Ui.new(true)
    mut c := kit.Canvas.new()
    panels.card(mut c, ui, kit.Rect(x: 0.0, y: 0.0, w: 200.0, h: 80.0), false)
    print(icons.draw_icon(mut c, "no-such-icon", 0.0, 0.0, 16.0, 0))   # false
    s := scroll.Stack.of([20.0, 30.0, 40.0], 0.0, 0.0)
    print(s.index_at(25.0))                           # 1
    l := list.list_state(list.ListStyle.Sidebar)
    print(l.selected == "")                           # true
    m := menu.menu_at("c", 0.0, 0.0, [menu.menu_item("a", "Open"), menu.menu_divider()])
    print(m.popup().id)                               # c
    print(sheet.Sheet.new().id == "")                 # true
    print(drag.moved(["a", "b", "c"], 0, 2))          # ["b", "a", "c"]
    pts, _, _ := chips.flow([(50.0, 20.0), (80.0, 20.0)], 100.0, 5.0)
    print(pts)                                        # [(0.0, 0.0), (0.0, 25.0)]
```

```ail rules=std.kit.10,std.kit.11,std.kit.12
use std.app
use std.kit
use std.kit.editor
use std.kit.field
use std.kit.textedit

fn main()
    mut d := textedit.from_text("one two")
    d.move_to(d.end(), false)
    d.backspace(true, false)
    print(d.text())                                   # one 
    d.undo()
    print(d.text())                                   # one two
    ui := kit.Ui.new(false)
    mut f := field.new_field("name", "", 1)
    f.set_focused(true)
    r := kit.Rect(x: 0.0, y: 0.0, w: 200.0, h: 16.0)
    print(f.handle(app.key("a"), r, ui))              # Changed
    print(f.handle(app.key("enter"), r, ui))          # Submit
    mut e := editor.new_editor("lyrics", "[Chorus]\nla la", kit.Palette.light())
    e.set_gutter(42.0)
    e.set_marks([editor.LineMark(bold: true), editor.LineMark(label: "1", bar: 0xff9500)])
    print(e.text_x())                                 # 51.0
```
