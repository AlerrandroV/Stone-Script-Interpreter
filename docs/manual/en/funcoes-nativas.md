# Native functions

Native names ignore upper and lower case: `math.sin` and `math.Sin` are the same
function. `[x]` marks an optional argument.

## math

| Function | Gives back |
|---|---|
| `math.Abs(x)` | the value without its sign |
| `math.Sign(x)` | `-1`, `0` or `1` |
| `math.Min(a, b)`, `math.Max(a, b)` | the smallest and the largest; they also accept a list |
| `math.Clamp(x, min, max)` | `x` within the limits |
| `math.Lerp(a, b, t)` | the point between `a` and `b`; `t` goes from 0 to 1 |
| `math.Floor(x)`, `math.Ceil(x)`, `math.Round(x)` | rounds down, up, to the nearest |
| `math.FloorToInt(x)`, `math.CeilToInt(x)`, `math.RoundToInt(x)` | the same, as an integer |
| `math.Sqrt(x)` | square root |
| `math.Pow(x, y)` | `x` to the power of `y` |
| `math.Exp(x)`, `math.Log(x, base)` | exponential and logarithm |
| `math.Sin(a)`, `math.Cos(a)`, `math.Tan(a)` | trigonometry, in radians |
| `math.Asin(x)`, `math.Acos(x)`, `math.Atan(x)`, `math.Atan2(y, x)` | the inverses |
| `math.ToRad(d)`, `math.ToDeg(r)` | degrees and radians |
| `math.pi`, `math.e` | the constants |

`Round` takes a half to the nearest even number: `2.5` becomes `2`.

Animation curves, vectors, noise, statistics and matrices, which exist only in
`mindstone`, are in [Math for games](matematica.md).

## string

| Function | Gives back |
|---|---|
| `string.Size(s)` | how many letters there are |
| `string.Sub(s, start, [size])` | a piece; a start outside the text is an error |
| `string.IndexOf(s, search, [start])` | the position, or `-1`; upper and lower case are different |
| `string.Equals(a, b)` | `true` if they are identical |
| `string.Split(s, [separator…], [true])` | a list; `true` drops the empty ones; the default separator is a space |
| `string.Join(separator, list, [start], [count])` | the items in a single text |
| `string.Break(s, width)` | a list of lines, broken between words |
| `string.Format(template, values…)` | replaces `{0}`, `{1}`… with the values |
| `string.ToUpper(s)`, `string.ToLower(s)`, `string.Capitalize(s)` | upper case, lower case, first letter in upper case; unaccented letters only |

```stonescript rodar 50x5
>`1,1,@string.Format("{0} of {1}", 3, 10)@
>`1,2,@string.Join(" | ", string.Split("a,b,,c", ",", true))@
```

## int

`int.Parse(text)` turns a text into an integer. If it is not a number, it is an
error.

## color

Colors are texts in the form `#rrggbb`.

| Function | Gives back |
|---|---|
| `color.FromRGB(r, g, b)` | the color, with each part from 0 to 255 |
| `color.ToRGB(color)` | the list `[r, g, b]` |
| `color.Lerp(a, b, t)` | the mix of two colors |
| `color.Random()` | any color |

## storage

`storage.Get`, `storage.Set`, `storage.Has`, `storage.Incr`, `storage.Delete`
and `storage.Keys`: see [Saving data](dados.md).

## file

Reads and writes files, and looks after folders: `file.Read`, `file.Write`,
`file.Append`, `file.Exists`, `file.Size`, `file.Modified`, `file.List`,
`file.IsFolder`, `file.MakeFolder`, `file.Copy`, `file.Move`, `file.Delete` and
`file.Export`. See [Tools and files](ferramentas.md#reading-and-writing).

## Type

`Type(x)` gives back the name of the [type](variaveis.md#types) of `x`.

## Random numbers

| Name | Value |
|---|---|
| `rng` | integer from 0 to 9999, new each time it is read |
| `rngf` | number from 0 to 1 |

`rng % 6 + 1` is a die. With `--seed N`, the sequence repeats.

## time

| Name | Value |
|---|---|
| `time`, `totaltime` | frames since the start |
| `time.year`, `time.month`, `time.day` | the date of the local clock |
| `time.hour`, `time.minute`, `time.second` | the time |
| `utc.year`, `utc.month`, `utc.day`, `utc.hour`, `utc.minute`, `utc.second` | the same, in UTC |
| `time.FormatCasual(frames, [ms])` | such as `2m 13s` |
| `time.FormatDigital(frames, [ms])` | such as `2:13` |

The format functions count 30 frames per second. With `true` as the second
argument, they show the milliseconds.

## loc

| Name | Value |
|---|---|
| `loc.begin` | `true` only in the first frame |
| `loc.Leave()` | ends the game |
| `loc.name`, `loc.id` | the `config.title` |

`loc.loop`, `loc.stars`, `loc.gp`, `loc.isQuest`, `loc.averageTime`,
`loc.bestTime` and `loc.Pause()` exist for Stone Story scripts and have no effect
here (they are `false` or `0`). The same goes for `player.name`,
`player.direction` and `draw.Player`.

## Other objects

- `draw`: [Drawing and colors](desenho.md)
- `image`: [Images](imagens.md)
- `json`: [JSON](json.md)
- `http`: [Network](rede.md)
- `key`, `keyboard`, `gamepad`: [Keyboard and gamepad](teclado.md)
- `mouse`, `touch`, `input`: [Mouse and touch](mouse-e-toque.md)
- `ui`: [ui reference](referencia-ui.md)
- `audio`: [Sound and music](som.md)
- `lua`: [Lua](lua.md)
- `config`, `screen`, `sys`, `web`: [Configuration and system](configuracao.md)
