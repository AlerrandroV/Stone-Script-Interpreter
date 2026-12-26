# Drawing and colors

<!-- arte: desenho 7 -->

The screen is a grid of characters. Column 0 is on the left and line 0 at the
top. It is cleared every frame, so always draw everything again.

## Prints

| Form | Where it writes |
|---|---|
| `` >`x,y,#color,text `` | from the top left corner |
| `>cx,y,#color,text` | from the center of the screen |
| `>text` | piled up in the top left corner |

The color is optional. `@…@` puts values anywhere, even in the positions:

```stonescript rodar 40x6
var x
x = 15 + math.RoundToInt(math.Sin(time * 0.1) * 12)
>`@x@,1,#yellow,●
>c-4,0,#cyan,centered
```

`>o`, `>h` and `>f` exist for the original game (player and enemy) and here use
the center of the screen.

- `\n` in the text breaks the line.
- `#` in the text is transparent; a space erases what is behind.
- Everything after the last comma is text, without quotes.

## Rectangles

```stonescript rodar 40x7
draw.Bg(0, 0, #1a1a3a, 40, 7)
draw.Box(2, 1, 16, 5, #ffd75f, 2)
draw.Box(21, 1, 16, 5, #7fd7ff, -3)
>`5,3,#ffffff,style 2
>`24,3,#ffffff,style -3
```

| Function | Does |
|---|---|
| `draw.Bg(x, y, color)` | paints the background of a cell |
| `draw.Bg(x, y, color, w, h)` | paints the background of a rectangle |
| `draw.Box(x, y, w, h, color, style)` | draws a frame |
| `draw.Clear()` | erases what was already drawn in this frame |
| `draw.GetSymbol(x, y)` | the character that was there in the previous frame |

### Frame styles

```stonescript rodar 58x5
for i = 1..8
  draw.Box((i - 1) * 7 + 1, 1, 6, 3, #ffd75f, i)
  >`@(i - 1) * 7 + 3@,2,@i@
```

A negative style leaves the center transparent.

## Order of the layers

From back to front: `draw.Bg` and `draw.Box`, then the
[components](interface.md), then the prints. Inside each layer, what is drawn
later covers what came before.

## Colors

| Form | Example |
|---|---|
| hexadecimal | `#ff8800` or `#f80` |
| name | `#white` `#black` `#gray` `#red` `#green` `#blue` `#yellow` `#cyan` `#magenta` `#orange` `#purple` |
| rainbow | `#rain`, or `#rainFF` to `#rain00` with the brightness |

```stonescript rodar 40x4
>`2,0,#rainFF,A rainbow that moves
for x = 0..35
  draw.Bg(2 + x, 2, color.Lerp(#ff0055, #0088ff, x / 35.0))
```

`color` mixes and converts colors: see
[Native functions](funcoes-nativas.md#color).
