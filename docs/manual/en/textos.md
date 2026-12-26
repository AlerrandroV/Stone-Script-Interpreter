# Strings and ASCII

## Strings

Strings go between quotes. `+` joins them, and `@…@` puts a value inside a
[print](desenho.md#prints):

```stonescript rodar 40x4
var name = "Ana"
var phrase = "Hello, " + name + "!"
>`1,1,@phrase@ (@string.Size(phrase)@ letters)
```

Positions start at 0 and count letters, not bytes: `string.Size("café")` is 4.

| I need | Use |
|---|---|
| a piece | `string.Sub(s, 2, 3)`: 3 letters from position 2 |
| to search | `string.IndexOf(s, "x")`: the position, or `-1` |
| to split | `string.Split("a,b", ",")`: `[a, b]` |
| to join | `string.Join("-", [1, 2])`: `"1-2"` |
| to compare exactly | `string.Equals(a, b)` |
| to break into lines | `string.Break(s, 20)` |

They are all in [Native functions](funcoes-nativas.md#string).

## Quotes and line breaks

There are no escape codes between the quotes: `\"` does not work. In prints and
in the texts of `ui`, the two characters `\n` break the line when it is drawn.

To keep quotes or a real line break in a variable, use an `ascii` block:

```stonescript rodar 40x4
var QUOTE = ascii
"
asciiend
>`1,1,She said @QUOTE@hi@QUOTE@.
```

## ascii blocks

Between `ascii` and `asciiend` everything is text, with its spaces and lines:

```stonescript rodar 40x7
var cat = ascii
 /\_/\
( o.o )
 > ^ <
asciiend
>`@time / 4 % 40@,2,#ffd75f,@cat@
```

`#` inside the drawing is **transparent**: it lets you see what is behind. A
space erases what is behind.

Several figures in a list use `^` to continue the line:

```stonescript rodar 40x5
var pictures = [ascii
 o
/|\
/ \
asciiend
^, ascii
\o/
 |
/ \
asciiend
^]
>`4,1,@pictures[time / 10 % 2]@
```

For larger animations, see [Animation and stages](animacao.md).
