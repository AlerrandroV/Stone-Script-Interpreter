# Funciones nativas

Los nombres nativos ignoran mayúsculas y minúsculas: `math.sin` y `math.Sin` son
la misma función. `[x]` marca un argumento opcional.

## math

| Función | Devuelve |
|---|---|
| `math.Abs(x)` | el valor sin signo |
| `math.Sign(x)` | `-1`, `0` o `1` |
| `math.Min(a, b)`, `math.Max(a, b)` | el menor y el mayor; también aceptan una lista |
| `math.Clamp(x, min, max)` | `x` dentro de los límites |
| `math.Lerp(a, b, t)` | el punto entre `a` y `b`; `t` va de 0 a 1 |
| `math.Floor(x)`, `math.Ceil(x)`, `math.Round(x)` | redondea hacia abajo, hacia arriba, al más cercano |
| `math.FloorToInt(x)`, `math.CeilToInt(x)`, `math.RoundToInt(x)` | lo mismo, como entero |
| `math.Sqrt(x)` | raíz cuadrada |
| `math.Pow(x, y)` | `x` elevado a `y` |
| `math.Exp(x)`, `math.Log(x, base)` | exponencial y logaritmo |
| `math.Sin(a)`, `math.Cos(a)`, `math.Tan(a)` | trigonometría, en radianes |
| `math.Asin(x)`, `math.Acos(x)`, `math.Atan(x)`, `math.Atan2(y, x)` | las inversas |
| `math.ToRad(g)`, `math.ToDeg(r)` | grados y radianes |
| `math.pi`, `math.e` | las constantes |

`Round` lleva la mitad al número par más cercano: `2.5` se convierte en `2`.

Las curvas de animación, los vectores, el ruido, la estadística y las matrices,
que existen solo en `mindstone`, están en
[Matemáticas para juegos](matematica.md).

## string

| Función | Devuelve |
|---|---|
| `string.Size(s)` | cuántas letras hay |
| `string.Sub(s, inicio, [tamaño])` | un trozo; un inicio fuera del texto es un error |
| `string.IndexOf(s, busca, [inicio])` | la posición, o `-1`; distingue mayúsculas de minúsculas |
| `string.Equals(a, b)` | `true` si son idénticos |
| `string.Split(s, [separador…], [true])` | una lista; `true` descarta los vacíos; el separador predeterminado es el espacio |
| `string.Join(separador, lista, [inicio], [cantidad])` | los elementos en un solo texto |
| `string.Break(s, ancho)` | una lista de líneas, partidas entre palabras |
| `string.Format(modelo, valores…)` | cambia `{0}`, `{1}`… por los valores |
| `string.ToUpper(s)`, `string.ToLower(s)`, `string.Capitalize(s)` | mayúsculas, minúsculas, primera letra en mayúscula; solo letras sin acento |

```stonescript rodar 50x5
>`1,1,@string.Format("{0} de {1}", 3, 10)@
>`1,2,@string.Join(" | ", string.Split("a,b,,c", ",", true))@
```

## int

`int.Parse(texto)` convierte un texto en un entero. Si no es un número, es un
error.

## color

Los colores son textos con la forma `#rrggbb`.

| Función | Devuelve |
|---|---|
| `color.FromRGB(r, g, b)` | el color, con cada parte de 0 a 255 |
| `color.ToRGB(color)` | la lista `[r, g, b]` |
| `color.Lerp(a, b, t)` | la mezcla de dos colores |
| `color.Random()` | un color cualquiera |

## storage

`storage.Get`, `storage.Set`, `storage.Has`, `storage.Incr`, `storage.Delete` y
`storage.Keys`: mira [Guardar datos](dados.md).

## file

Lee y escribe archivos, y se ocupa de carpetas: `file.Read`, `file.Write`,
`file.Append`, `file.Exists`, `file.Size`, `file.Modified`, `file.List`,
`file.IsFolder`, `file.MakeFolder`, `file.Copy`, `file.Move`, `file.Delete` y
`file.Export`. Mira [Herramientas y archivos](ferramentas.md#leer-y-escribir).

## Type

`Type(x)` devuelve el nombre del [tipo](variaveis.md#tipos) de `x`.

## Números al azar

| Nombre | Valor |
|---|---|
| `rng` | entero de 0 a 9999, nuevo en cada lectura |
| `rngf` | número de 0 a 1 |

`rng % 6 + 1` es un dado. Con `--seed N`, la secuencia se repite.

## time

| Nombre | Valor |
|---|---|
| `time`, `totaltime` | frames desde el inicio |
| `time.year`, `time.month`, `time.day` | la fecha del reloj local |
| `time.hour`, `time.minute`, `time.second` | la hora |
| `utc.year`, `utc.month`, `utc.day`, `utc.hour`, `utc.minute`, `utc.second` | lo mismo, en UTC |
| `time.FormatCasual(frames, [ms])` | como `2m 13s` |
| `time.FormatDigital(frames, [ms])` | como `2:13` |

Las funciones de formato cuentan 30 frames por segundo. Con `true` como segundo
argumento, muestran los milisegundos.

## loc

| Nombre | Valor |
|---|---|
| `loc.begin` | `true` solo en el primer frame |
| `loc.Leave()` | termina el juego |
| `loc.name`, `loc.id` | el `config.title` |

`loc.loop`, `loc.stars`, `loc.gp`, `loc.isQuest`, `loc.averageTime`,
`loc.bestTime` y `loc.Pause()` existen por los scripts de Stone Story y no tienen
efecto aquí (valen `false` o `0`). Lo mismo con `player.name`,
`player.direction` y `draw.Player`.

## Otros objetos

- `draw`: [Dibujo y colores](desenho.md)
- `image`: [Imágenes](imagens.md)
- `json`: [JSON](json.md)
- `http`: [Red](rede.md)
- `key`, `keyboard`, `gamepad`: [Teclado y mando](teclado.md)
- `mouse`, `touch`, `input`: [Ratón y toque](mouse-e-toque.md)
- `ui`: [Referencia de ui](referencia-ui.md)
- `audio`: [Sonido y música](som.md)
- `lua`: [Lua](lua.md)
- `config`, `screen`, `sys`, `web`: [Configuración y sistema](configuracao.md)
