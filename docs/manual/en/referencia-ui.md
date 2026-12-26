# ui reference

To get started, read [Interface components](interface.md). What is marked with ◆
belongs to `mindstone` only and does not exist in the `ui` of Stone Story.

## ui

| Use | Does |
|---|---|
| `ui.root` | the panel that contains everything |
| `ui.AddPanel()` | creates a [panel](#panel) |
| `ui.AddText([text])` | creates a [text](#text) |
| `ui.AddButton()` | creates a [button](#button) |
| `ui.AddAnim(pictures)` | creates an [animation](#anim) |
| `ui.AddCanvas()` | creates a [canvas](#canvas) |
| `ui.AddScroll()` ◆ | creates a panel with [scrolling](#scroll) |
| `ui.AddTable()` ◆ | creates a [table](#table) |
| `ui.AddList()` ◆ | creates a [list](#list) |
| `ui.AddTabs()` ◆ | creates [tabs](#tabs) |
| `ui.AddInput()` ◆ | creates a [text field](#input) |
| `ui.AddStage([code])` ◆ | creates a [stage](#stage) |
| `ui.AddStyle(text)` | creates a frame style and gives back its number |
| `ui.Clear()` | takes everything off the screen |
| `ui.typing` ◆ | `true` if a field or a stage has the keyboard |

Every component is born inside `ui.root`. `panel.Add(c)` moves it elsewhere.

`ui.AddStyle` takes 9 characters: the top line, the middle one and the bottom
one.

```stonescript rodar 40x7
var style = ui.AddStyle("*=*! !*=*")
?loc.begin
  var p = ui.AddPanel()
  p.style = style
  p.color = #ffd75f
```

## component

Every component has:

| Property | Default | Meaning |
|---|---|---|
| `component.x`, `component.y` | 0 | offset from where it is attached |
| `component.w`, `component.h` | 20 × 5 | size; varies with the type |
| `component.dock` | `center_center` | point of the parent where it is attached |
| `component.anchor` | `center_center` | point of the component that is attached there |
| `component.dx`, `component.dy` | `center` | the two parts of `dock` |
| `component.ax`, `component.ay` | `center` | the two parts of `anchor` |
| `component.absoluteX`, `component.absoluteY` | | position on the screen (read-only) |
| `component.parent` | | the panel that contains it (read-only) |
| `component.visible` | `inherit` | `true`, `false` or `inherit` (like the parent) |
| `component.bg` ◆ | `""` | background color |

`component.Recycle()` takes the component off the screen.

## panel

| Use | Meaning |
|---|---|
| `panel.color` | color of the frame |
| `panel.style` | 1 to 8, the [styles of draw.Box](desenho.md#frame-styles); a negative one has a transparent center; 0 ◆ has no frame |
| `panel.clip` | `true` cuts what goes out of the panel |
| `panel.children` | list of the components inside |
| `panel.Add(c, [position])` | puts `c` in the panel; the position sets the drawing order |
| `panel.Remove(c)` | takes out a component, or the one with that number |
| `panel.Clear()` | takes them all out |

## scroll

A panel ◆ with everything from [panel](#panel), with `clip` already on and no
frame. It scrolls with the wheel, by dragging with a finger or with the bar.

| Property | Meaning |
|---|---|
| `scroll.scrollY` | the first visible line |
| `scroll.maxScroll` | the largest value of `scrollY` (read-only) |
| `scroll.contentH` | the height of the contents (read-only) |
| `scroll.bar` | shows the bar |

## text

| Use | Meaning |
|---|---|
| `text.text` | the text, with its [marks](interface.md#text-with-colors-and-links) |
| `text.color` | the color |
| `text.align` | `left`, `center` or `right` |
| `text.lines` | the lines after wrapping, without marks (read-only) |
| `text.wrap` ◆ | `true` wraps at the width |
| `text.Fit()` ◆ | adjusts `h` to the text and gives back the height |
| `text.SetLinked(f)` ◆ | calls `f(text, target)` when a link is clicked |

Without a `w` set, the width is that of the longest line.

## button

| Use | Meaning |
|---|---|
| `button.text` | what is written |
| `button.tcolor` | color of the text |
| `button.bcolor` | color of the frame |
| `button.hcolor` | highlight color |
| `button.style` | as in `panel.style`; with `h` below 3 there is no frame |
| `button.align` ◆ | `left`, `center` or `right` |
| `button.hover` ◆ | `true` with the pointer on it |
| `button.sound` | kept, but without sound |
| `button.SetPressed(f)` | calls `f(button)` on a click |
| `button.SetDown(f)` | when the button is pressed |
| `button.SetUp(f)` | when it is released on top of it |

The functions you give can have fewer parameters, or none.

## anim

The pictures are in a single text, separated by a `%%` line. `#` is transparent.

| Use | Meaning |
|---|---|
| `anim.color` | the color |
| `anim.duration` | length of the round, in frames |
| `anim.loop` | starts again when it ends |
| `anim.playOnStart` | starts by itself |
| `anim.frame` | the current picture |
| `anim.playing`, `anim.paused` | the state (read-only) |
| `anim.flipX`, `anim.flipY` | mirrors |
| `anim.pivotX`, `anim.pivotY` | fine adjustment of the position |
| `anim.gamePause` | accepted, without effect |
| `anim.Play()`, `anim.Pause()`, `anim.Stop()` | play, pause, go back to the start |
| `anim.Load(pictures)` | changes the pictures |
| `anim.AddLayer(pictures)` | puts another layer on top, in sync, and gives it back |

## canvas

| Use | Meaning |
|---|---|
| `canvas.Set(letter)` | fills everything |
| `canvas.Set(x, y, letter)` | paints a cell |
| `canvas.Set(x, y, color, letter)` | with the color of the letter |
| `canvas.Set(x, y, color, background, letter)` | with both colors |
| `canvas.SetFG(color)`, `canvas.SetFG(x, y, color)` | only the color of the letter |
| `canvas.SetBG(color)`, `canvas.SetBG(x, y, color)` | only the background |
| `canvas.Get(x, y)` | the letter that is there |
| `canvas.Print(x, y, color, text)` ◆ | writes a text |
| `canvas.Clear()` ◆ | erases everything |
| `canvas.blend` | how it mixes with what is behind: `opaque`, `multiply`, `divide`, `add`, `subtract` |

Painting outside the canvas does nothing.

## table

| Use | Meaning |
|---|---|
| `table.rows` | a list of rows, each one a list of cells |
| `table.header` | `true` highlights the first row |
| `table.color`, `table.hcolor`, `table.bcolor` | colors of the text, the header and the borders |
| `table.lines` | the lines drawn (read-only) |
| `table.Fit()` | adjusts `h` and gives back the height |
| `table.SetLinked(f)` | as in `text.SetLinked` |

With a `w` smaller than the contents, the cells wrap over several lines. After
changing the data, assign `rows` again.

## list

| Use | Meaning |
|---|---|
| `list.items` | list of texts |
| `list.selected` | the number of the chosen item |
| `list.color`, `list.scolor`, `list.sbg` | colors of the item, of the chosen one and of its background |
| `list.SetChanged(f)` | calls `f(list, number)` when one is chosen |
| `list.scrollY`, `list.maxScroll` | as in `scroll` |

## tabs

Like a list, lying on one line: `tabs.items`, `tabs.selected`, `tabs.color`,
`tabs.scolor`, `tabs.sbg` and `tabs.SetChanged(f)`.

```stonescript rodar 40x5
var tabs
?loc.begin
  tabs = ui.AddTabs()
  tabs.items = [Map, Items, Help]
  tabs.w = 30
  tabs.y = -1
>`6,3,Tab @tabs.selected@: @tabs.items[tabs.selected]@
```

## input

| Use | Meaning |
|---|---|
| `input.text` | what is written |
| `input.placeholder` | the hint shown when it is empty |
| `input.limit` | maximum number of letters |
| `input.focused` | whether it has the keyboard; can be assigned |
| `input.color`, `input.bcolor`, `input.hcolor` | colors of the text, the frame and the frame with focus |
| `input.style` | as in `panel.style` |
| `input.SetChanged(f)` | calls `f(field, text)` at each change |
| `input.SetSubmitted(f)` | calls `f(field, text)` on Enter |

Esc takes the focus away. On a phone, in the app or in the browser, touching the
field opens the keyboard.

## stage

Runs another script inside a rectangle. See
[Stages](animacao.md#stages-uiaddstage).

| Use | Meaning |
|---|---|
| `stage.code` | the script; assigning starts over |
| `stage.paused` | freezes |
| `stage.running` | whether it is running (read-only) |
| `stage.error` | the last error message, or `""` (read-only) |
| `stage.focused` | whether it has the keyboard; can be assigned |
| `stage.Restart()` | starts over from zero |
