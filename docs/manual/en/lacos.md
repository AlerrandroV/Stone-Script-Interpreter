# Loops

<!-- arte: lacos 7 -->

## Counting

`for i = a..b` repeats the block with `i` going from `a` to `b`, **including
both**:

```stonescript rodar 40x4
for i = 1..5
  >`@i * 4@,1,#a8e08a,@i@
```

If `a` is larger than `b`, it counts down:

```stonescript rodar 40x4
for i = 5..1
  >`@(5 - i) * 4@,1,#ff875f,@i@
```

> [!WARNING]
> Because it goes down by itself, `for i = 0..list.Count() - 1` with an empty
> list runs with `0` and `-1`. Test first whether there are items, or go through
> the list directly.

## Going through a list

```stonescript rodar 40x5
var y
y = 0
for fruit : [apple, "pear", grape]
  >`2,@y@,@fruit@
  y++
```

Do not add or remove items while you go through the list.

## Leaving and skipping

`break` ends the loop, and `continue` skips to the next round:

```stonescript rodar 40x4
for i = 1..10
  ?i % 2 = 0
    continue
  ?i > 7
    break
  >`@i * 3@,1,@i@
```

Both apply to the innermost loop.

## Loops inside loops

```stonescript rodar 40x6
for y = 0..5
  for x = 0..39
    ?(x + y + time / 6) % 4 = 0
      >`@x@,@y@,#7fd7ff,░
```

## Repeating forever?

No need: the [whole script](frames.md) already repeats every frame. An endless
loop would freeze the screen.
