# How a script runs

<!-- arte: frames 7 -->

A StoneScript script runs **whole, from top to bottom, once per frame**. There
is no main loop to write: `mindstone` repeats the file 30 times per second (or
as [`config.fps`](configuracao.md#config) says) and shows the result.

In each frame:

1. the screen is cleared;
2. the keyboard, the mouse and touches are read;
3. the script runs from start to end;
4. what it drew appears.

## What stays between frames

Variables stay. `var` only gives the initial value the **first time** the line
runs:

```stonescript rodar 40x3
var counter = 0
counter++
>`1,1,This script ran @counter@ times
```

Without this rule, `counter` would go back to zero every frame.

> [!WARNING]
> The rule also applies inside a `for` or a `?` that is outside a function:
> `var sum = 0` there sets it to zero only once. To reset it every frame,
> declare it on one line and assign it on another. Inside a
> [function](funcoes.md), `var` starts over at each call.

```stonescript rodar 40x3
var sum
sum = 0
for i = 1..4
  sum = sum + i
>`1,1,The sum is always @sum@
```

## Running something only once

`loc.begin` is true only in the first frame. It is the place to set up the game:

```stonescript rodar 40x3
var stars = []
?loc.begin
  for i = 1..12
    stars.Add([rng % 40, rng % 3])
for s : stars
  >`@s[0]@,@s[1]@,#ffd75f,*
```

## Measuring time

`time` counts the frames since the start. With `%` you can act from time to
time:

```stonescript rodar 40x3
?time % 30 < 15
  >`1,1,#red,● RECORDING
```

At 30 frames per second, `time / 30` is the number of seconds gone by.

A variable can keep the value of a given frame. The difference tells how long
ago that was:

```stonescript rodar 40x3
var start = 0
?time - start >= 60
  start = time
>`1,1,Starts over every 60 frames: @time - start@
```

## The end

`loc.Leave()` ends the game. Esc leaves too, except in the browser, where the
script receives the key.
