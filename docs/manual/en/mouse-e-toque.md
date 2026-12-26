# Mouse and touch

## Mouse

```stonescript rodar 40x8
?mouse.present
  >`@mouse.x@,@mouse.y@,#ffd75f,+
var click = [20, 4]
?mouse.Pressed()
  click = [mouse.x, mouse.y]
>`@click[0]@,@click[1]@,#red,X
>`0,0,#gray,Click somewhere
```

| Use | Value |
|---|---|
| `mouse.x`, `mouse.y` | the cell under the pointer, or `-1` before the first movement |
| `mouse.Down(button)` | `true` while it is held |
| `mouse.Pressed(button)`, `mouse.Released(button)` | only in the frame when it changed |
| `mouse.wheel` | turn of the wheel in this frame; up is positive |
| `mouse.In(x, y, w, h)` | whether the pointer is in the rectangle |
| `mouse.present` | whether there has been any mouse event |

Buttons: `left` (the default), `right` and `middle`.

It works in modern terminals, in the window, on Android with a mouse and in the
browser. In tmux, turn it on with `set -g mouse on`.

## Touch

Each finger gets a number from 0 to 9 while it is on the screen:

| Use | Value |
|---|---|
| `touch.Down(i)`, `touch.Pressed(i)`, `touch.Released(i)` | as with the mouse; without `i`, any finger |
| `touch.x`, `touch.y` | the first finger, or the last touch |
| `touch.X(i)`, `touch.Y(i)` | where finger `i` is |
| `touch.StartX(i)`, `touch.StartY(i)` | where it landed |
| `touch.count` | how many fingers there are |
| `touch.In(x, y, w, h)` | whether there is a finger in the rectangle now |
| `touch.PressedIn(x, y, w, h)` | whether a finger landed there in this frame |

The left mouse button also counts as finger 0. A game made for touch works on a
computer without any change:

```stonescript rodar 40x6
var score = 0
?touch.PressedIn(12, 1, 16, 4)
  score++
draw.Box(12, 1, 16, 4, #7fd7ff, 3)
>`15,2,Touch here
>`15,3,#ffd75f,@score@
```

For ready-made buttons, use [ui](interface.md).

## A single pointer

`input.x` and `input.y` are the position of the mouse or of the last touch,
whichever came last. They exist in the original game too.

## Virtual stick

`touch.StartX` tells where the finger landed, and the distance to it is the
direction:

```stonescript
var dx = 0
dx = 0
?touch.Down(0)
  dx = math.Clamp(touch.X(0) - touch.StartX(0), -5, 5)
```
