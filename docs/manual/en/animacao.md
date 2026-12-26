# Animation and stages

## Animation by hand

A drawing changes with `time`. It is the simplest way:

```stonescript rodar 40x4
var spin = ["|", "/", "-", "\"]
>`2,1,#ffd75f,@spin[time / 5 % 4]@ loading
```

Sine functions give smooth movement:

```stonescript rodar 40x7
for x = 0..39
  var y = 0
  y = 3 + math.RoundToInt(math.Sin(x * 0.3 + time * 0.1) * 2.5)
  >`@x@,@y@,#7fd7ff,~
```

## A sheet of pictures: ui.AddAnim

For figures drawn picture by picture, separate the pictures with `%%`:

```stonescript rodar 40x7
var sheet = ascii
 o
/|\
/ \
%%
\o/
 |
/ \
%%
\o
 |\
/ \
asciiend
?loc.begin
  var a = ui.AddAnim(sheet)
  a.duration = 45
  a.loop = true
  a.color = #ffd75f
  a.Play()
```

The animation starts with `a.Play()`, or by itself with `a.playOnStart = true`.
`duration` is the length of the whole round, in frames. `a.Pause()`, `a.Play()`
and `a.Stop()` control it, and `flipX` mirrors it. `#` is transparent.

## Painting cells: ui.AddCanvas

A canvas keeps what was painted, unlike the screen, which is cleared every
frame:

```stonescript rodar 40x8
var c
?loc.begin
  c = ui.AddCanvas()
  c.w = 40
  c.h = 8
c.Set(rng % 40, rng % 8, color.Random(), "█")
```

## Stages: ui.AddStage

A stage runs **another script** inside a rectangle, isolated: it has its own
variables, its own screen, and a storage kept only in memory. The animations and
the examples of this manual are stages.

```stonescript rodar 40x9
var code = ascii
draw.Bg(0, 0, #202040, screen.w, screen.h)
>`@time / 3 % screen.w@,2,#ffd75f,●
>`1,0,another script
asciiend
?loc.begin
  var p = ui.AddStage(code)
  p.w = 24
  p.h = 5
```

- The stage's `screen.w` and `screen.h` are its own size.
- It runs only while it is visible. `p.paused = true` freezes it, and
  `p.Restart()` starts it over.
- It gets the keyboard after a click; Esc gives it back.
- An error appears on the stage's last line and in `p.error`, without stopping
  the game outside.
- Stages can have stages inside, up to 3 levels.

To load a file, use `ui.AddStage(file.Read("scene.ss"))`.
