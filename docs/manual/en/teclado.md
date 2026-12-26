# Keyboard and gamepad

<!-- arte: teclado 7 -->

## Actions: key

`key` works as in the original game: a text with the active actions. It serves
the keyboard and the gamepad at the same time.

| Action | Keyboard | Gamepad |
|---|---|---|
| `left` `right` `up` `down` | arrows or WASD | d-pad or stick |
| `primary` | Enter or Space | A / ✕ |
| `back` | X | B / ○ |
| `ability1` `ability2` | Q, E | X, Y / □, △ |
| `bumpL` `bumpR` | Z, C | L1, R1 |

```stonescript rodar 40x5
var x = 20
?key = left
  x--
?key = right
  x++
?key = primaryBegin
  x = 20
>`@x@,2,#ffd75f,@
>`1,0,#gray,key: @key@
```

`leftBegin` is there only in the frame when the key went down, and `leftEnd` in
the frame when it came up.

## Keys: keyboard

To read any key (it does not exist in the original game):

| Use | Value |
|---|---|
| `keyboard.Down(key)` | `true` while it is held |
| `keyboard.Pressed(key)` | only in the frame when it went down |
| `keyboard.Released(key)` | only in the frame when it came up |
| `keyboard.Held()` | list of the keys held |
| `keyboard.text` | what was typed in this frame, with accents |

```stonescript rodar 40x5
>`1,1,Held: @keyboard.Held()@
var last = ""
?string.Size(keyboard.text) > 0
  last = keyboard.text
>`1,2,Last text: @last@
```

Names: `a` to `z`, `0` to `9`, `space`, `enter`, `tab`, `backspace`, `delete`,
`escape`, `up`, `down`, `left`, `right`, `shift`, `ctrl`, `alt`, `f1` to `f12`,
`home`, `end`, `pageup`, `pagedown`, `insert`, `numpad0` to `numpad9`, and the
punctuation: `minus`, `equals`, `comma`, `period`, `slash`, `semicolon`,
`apostrophe`, `grave`, `leftbracket`, `rightbracket`, `backslash`.

> [!NOTE]
> Esc closes the game in the terminal, in the window and on Android, so it does
> not reach the script. In the browser, it does.

### Releasing keys in the terminal

Ordinary terminals do not tell when a key comes up. `mindstone` gets the exact
moment in kitty, WezTerm, foot, Ghostty and on Windows. In the others, it is
estimated from the repetition of the key. In the window (`--window`) it is
always exact.

## Gamepads: gamepad

Up to 4 gamepads, in the window, on Android and in the browser. The index `i`
goes from 0 to 3 and can be left out.

| Use | Value |
|---|---|
| `gamepad.Down(button, i)` | `true` while it is held |
| `gamepad.Pressed(button, i)`, `gamepad.Released(button, i)` | only in the frame when it changed |
| `gamepad.Held(i)` | list of the buttons held |
| `gamepad.lx`, `gamepad.ly`, `gamepad.rx`, `gamepad.ry` | sticks, from -1 to 1; down is positive |
| `gamepad.l2`, `gamepad.r2` | triggers, from 0 to 1 |
| `gamepad.Axis(axis, i)` | one axis of any gamepad |
| `gamepad.connected`, `gamepad.count` | whether there is a gamepad, and how many |
| `gamepad.name`, `gamepad.Name(i)`, `gamepad.IsConnected(i)` | name and connection |

Buttons: `a` `b` `x` `y` (or `cross` `circle` `square` `triangle`), `l1` `r1`
`l2` `r2` `l3` `r3`, `start` (`options`), `select` (`share`), `home` (`ps`) and
`up` `down` `left` `right`. The `home` button leaves the game, except in the
browser.
