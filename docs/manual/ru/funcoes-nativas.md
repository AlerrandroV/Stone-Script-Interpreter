# Встроенные функции

Во встроенных именах заглавные и строчные буквы не различаются: `math.sin` и
`math.Sin` — одна и та же функция. `[x]` — необязательный аргумент.

## math

| Функция | Что возвращает |
|---|---|
| `math.Abs(x)` | значение без знака |
| `math.Sign(x)` | `-1`, `0` или `1` |
| `math.Min(a, b)`, `math.Max(a, b)` | меньшее и большее; принимают и список |
| `math.Clamp(x, min, max)` | `x` в заданных пределах |
| `math.Lerp(a, b, t)` | точка между `a` и `b`; `t` — от 0 до 1 |
| `math.Floor(x)`, `math.Ceil(x)`, `math.Round(x)` | округление вниз, вверх, к ближайшему |
| `math.FloorToInt(x)`, `math.CeilToInt(x)`, `math.RoundToInt(x)` | то же, но целым числом |
| `math.Sqrt(x)` | квадратный корень |
| `math.Pow(x, y)` | `x` в степени `y` |
| `math.Exp(x)`, `math.Log(x, base)` | экспонента и логарифм |
| `math.Sin(a)`, `math.Cos(a)`, `math.Tan(a)` | тригонометрия, в радианах |
| `math.Asin(x)`, `math.Acos(x)`, `math.Atan(x)`, `math.Atan2(y, x)` | обратные функции |
| `math.ToRad(d)`, `math.ToDeg(r)` | градусы и радианы |
| `math.pi`, `math.e` | константы |

`Round` округляет половину к ближайшему чётному числу: `2.5` становится `2`.

Кривые анимации, векторы, шум, статистика и матрицы, которые есть только в
`mindstone`, — на странице [Математика для игр](matematica.md).

## string

| Функция | Что возвращает |
|---|---|
| `string.Size(s)` | сколько в строке букв |
| `string.Sub(s, start, [size])` | кусок; начало за пределами строки — ошибка |
| `string.IndexOf(s, search, [start])` | позиция или `-1`; заглавные и строчные различаются |
| `string.Equals(a, b)` | `true`, если строки одинаковы |
| `string.Split(s, [separator…], [true])` | список; `true` отбрасывает пустые; разделитель по умолчанию — пробел |
| `string.Join(separator, list, [start], [count])` | элементы одной строкой |
| `string.Break(s, width)` | список строк, разбитых между словами |
| `string.Format(template, values…)` | заменяет `{0}`, `{1}`… значениями |
| `string.ToUpper(s)`, `string.ToLower(s)`, `string.Capitalize(s)` | заглавные, строчные, первая буква заглавная; только латинские буквы без знаков |

```stonescript rodar 50x5
>`1,1,@string.Format("{0} из {1}", 3, 10)@
>`1,2,@string.Join(" | ", string.Split("a,b,,c", ",", true))@
```

## int

`int.Parse(text)` превращает строку в целое число. Если это не число — ошибка.

## color

Цвета — это строки вида `#rrggbb`.

| Функция | Что возвращает |
|---|---|
| `color.FromRGB(r, g, b)` | цвет, каждая часть — от 0 до 255 |
| `color.ToRGB(color)` | список `[r, g, b]` |
| `color.Lerp(a, b, t)` | смесь двух цветов |
| `color.Random()` | случайный цвет |

## storage

`storage.Get`, `storage.Set`, `storage.Has`, `storage.Incr`, `storage.Delete` и
`storage.Keys`: смотрите [Сохранение данных](dados.md).

## file

Читает и записывает файлы, работает с папками: `file.Read`, `file.Write`,
`file.Append`, `file.Exists`, `file.Size`, `file.Modified`, `file.List`,
`file.IsFolder`, `file.MakeFolder`, `file.Copy`, `file.Move`, `file.Delete` и
`file.Export`. Смотрите [Инструменты и файлы](ferramentas.md#чтение-и-запись).

## Type

`Type(x)` возвращает название [типа](variaveis.md#типы) `x`.

## Случайные числа

| Имя | Значение |
|---|---|
| `rng` | целое от 0 до 9999, новое при каждом чтении |
| `rngf` | число от 0 до 1 |

`rng % 6 + 1` — это игральная кость. С `--seed N` последовательность повторяется.

## time

| Имя | Значение |
|---|---|
| `time`, `totaltime` | кадры с начала |
| `time.year`, `time.month`, `time.day` | дата по местным часам |
| `time.hour`, `time.minute`, `time.second` | время |
| `utc.year`, `utc.month`, `utc.day`, `utc.hour`, `utc.minute`, `utc.second` | то же в UTC |
| `time.FormatCasual(frames, [ms])` | вроде `2m 13s` |
| `time.FormatDigital(frames, [ms])` | вроде `2:13` |

Функции форматирования считают по 30 кадров в секунду. Если второй аргумент — `true`,
они показывают миллисекунды.

## loc

| Имя | Значение |
|---|---|
| `loc.begin` | `true` только в первом кадре |
| `loc.Leave()` | завершает игру |
| `loc.name`, `loc.id` | значение `config.title` |

`loc.loop`, `loc.stars`, `loc.gp`, `loc.isQuest`, `loc.averageTime`,
`loc.bestTime` и `loc.Pause()` есть ради скриптов Stone Story и здесь ни на что не
влияют (они равны `false` или `0`). То же относится к `player.name`,
`player.direction` и `draw.Player`.

## Другие объекты

- `draw`: [Рисование и цвета](desenho.md)
- `image`: [Изображения](imagens.md)
- `json`: [JSON](json.md)
- `http`: [Сеть](rede.md)
- `key`, `keyboard`, `gamepad`: [Клавиатура и геймпад](teclado.md)
- `mouse`, `touch`, `input`: [Мышь и касания](mouse-e-toque.md)
- `ui`: [Справочник по ui](referencia-ui.md)
- `audio`: [Звук и музыка](som.md)
- `lua`: [Lua](lua.md)
- `config`, `screen`, `sys`, `web`: [Настройки и система](configuracao.md)
