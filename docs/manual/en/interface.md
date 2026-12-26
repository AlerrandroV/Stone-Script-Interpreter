# Interface components

<!-- arte: interface 7 -->

`ui` builds screens out of components: panels, buttons, lists, text fields. It
follows the `ui` of Stone Story and adds what larger programs were missing, such
as scrolling and tables. It works in the terminal, in the window, on Android and
in the browser.

## The first button

```stonescript rodar 40x8
var clicks = 0
var label

func OnClick(b)
  clicks++
  label.text = "Clicks: " + clicks

?loc.begin
  label = ui.AddText("Click the button")
  label.h = 1
  label.y = -2
  var b = ui.AddButton()
  b.text = "Click"
  b.h = 3
  b.y = 1
  b.SetPressed(OnClick)
```

Three differences from [prints](desenho.md):

- components are created **once**, in `?loc.begin`, and stay on the screen;
- to change something, change the property: `label.text = "…"`;
- a [function](funcoes.md#functions-as-values) tells you about the click.

`ui.Clear()` deletes everything, and `c.Recycle()` deletes one component.

## Position

`dock` chooses a point of the parent, `anchor` chooses a point of the component
itself, and the two are placed together. They almost always have the same value.
`x` and `y` move it from there.

```stonescript rodar 40x9
?loc.begin
  for place : [top_left, top_right, center_center, bottom_left, bottom_right]
    var t = null
    t = ui.AddText(place)
    t.h = 1
    t.anchor = place
    t.dock = place
```

The nine points are `top_left`, `top_center`, `top_right`, `center_left`,
`center_center` (the default), `center_right`, `bottom_left`, `bottom_center`
and `bottom_right`.

## Panels

A panel groups components. Move the panel, and everything goes along:

```stonescript rodar 40x9
var panel
?loc.begin
  panel = ui.AddPanel()
  panel.w = 24
  panel.h = 6
  panel.style = 3
  panel.color = #7fd7ff
  var t = ui.AddText("Inside the panel")
  t.Fit()
  panel.Add(t)
panel.x = math.RoundToInt(math.Sin(time * 0.05) * 7)
```

A text is born 5 lines tall, as in the original game. `t.Fit()` makes it as tall
as its text, which helps to center it.

`clip = true` cuts what goes out of the panel, and `bg` paints the background.

## Text with colors and links

```stonescript rodar 40x5
var notice = ""
func Open(t, target)
  notice = "clicked " + target
?loc.begin
  var t = ui.AddText("Some [color=#ffd75f]gold[/color] and a [link=home][color=#7fd7ff]link[/color][/link]")
  t.SetLinked(Open)
>`0,4,#gray,@notice@
```

| Mark | Effect |
|---|---|
| `[color=#color]…[/color]` | color of the letters |
| `[bg=#color]…[/bg]` | color of the background |
| `[link=target]…[/link]` | clickable; calls the function given to `SetLinked` |
| `[raw=N]` | shows the next N characters as they are |

## Lists, tabs and fields

```stonescript rodar 40x11
var list
var names = [apple, banana, grape, orange, lemon, mango, fig]

func Filter(field, text)
  var found = []
  for n : names
    ?string.IndexOf(n, text) >= 0
      found.Add(n)
  list.items = found

?loc.begin
  var field = ui.AddInput()
  field.placeholder = "Filter fruit"
  field.w = 24
  field.y = -4
  field.SetChanged(Filter)
  list = ui.AddList()
  list.w = 24
  list.h = 5
  list.y = 1
  list.items = names
```

Click the field to type. `ui.typing` tells whether some field has the keyboard,
so that the game does not react to the letters typed. On a phone, touching the
field opens the on-screen keyboard.

## Tables

```stonescript rodar 40x8
?loc.begin
  var t = ui.AddTable()
  t.rows = [["Name", "Score"], ["Ana", 120], ["Beto", 95]]
```

The first row is the header. To change the data, assign `rows` again.

## Scrolling

`ui.AddScroll()` is a panel that scrolls with the mouse wheel, with a finger or
with its bar. The contents can be taller than it:

```stonescript rodar 40x8
?loc.begin
  var r = ui.AddScroll()
  r.w = 30
  r.h = 7
  var y = 0
  for i = 1..20
    var t = null
    t = ui.AddText("Line " + i)
    t.anchor = top_left
    t.dock = top_left
    t.y = y
    r.Add(t)
    y++
```

## All the components

Every property and function is in the [ui reference](referencia-ui.md).
Animations and other scripts inside the screen are in
[Animation and stages](animacao.md).
