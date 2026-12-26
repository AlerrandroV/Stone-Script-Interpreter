# Variables and types

<!-- arte: variaveis 7 -->

## Creating and changing

```stonescript rodar 40x4
var life = 100
var name = "Ana"
life = life - 1
?life = 0
  life = 100
>`1,1,@name@ has @life@ life
```

- `var x = value` creates the variable. The initial value counts only the first
  time ([why](frames.md#what-stays-between-frames)).
- `var x` alone starts as `null`.
- `x = value` changes it, and `x++` and `x--` add and subtract 1.
- Names have unaccented letters, digits and `_`, and upper and lower case are
  different.

## Types

| Type | Example | `Type(x)` |
|---|---|---|
| integer (32 bits) | `42`, `-7` | `int` |
| number with decimals | `2.5` | `float` |
| text | `"hi"` | `string` |
| boolean | `true`, `false` | `bool` |
| empty | `null` | `null` |
| [list](listas.md) | `[1, 2, 3]` | `array` |
| [function](funcoes.md) | `NewStone` | `function` |
| object | `import caixa`, `math` | `object` |

```stonescript rodar 40x4
>`1,1,@Type(3)@ @Type(3.5)@ @Type(hi)@ @Type([])@
```

## Bare words

A word without quotes that is not the name of anything **counts as text**:

```stonescript rodar 40x3
var tint = blue
>`1,1,The color is @tint@
```

This is handy (`keyboard.Down(left)`), but it hides typing mistakes: `lfie` is
not an error, it becomes the text `"lfie"`. If a value shows up on the screen as
its own name, check the spelling.

> [!TIP]
> If you later create a variable called `blue`, the `blue` above becomes that
> variable. When in doubt, use quotes.

Colors such as `#red` and `#ff8800` are texts too and need no quotes.

## True or false

These are false: `false`, `null`, `0`, `0.0` and the empty text `""`. Everything
else is true, even empty lists.

## Scope

| Where it is born | Where it is valid |
|---|---|
| in the file | in the whole file, while the game runs |
| inside a function | only in that call |
| in the `for` | only inside the loop |
| inside a `?` | the same as outside it: `?` creates no scope |

Inside a function, `this.x` is always the file's variable `x`, even if there is
a parameter `x`.
