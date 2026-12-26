# Dibujo y colores

<!-- arte: desenho 7 -->

La pantalla es una cuadrícula de caracteres. La columna 0 está a la izquierda y
la línea 0, arriba. Se limpia en cada frame, así que dibuja siempre todo de
nuevo.

## Impresiones

| Forma | Dónde escribe |
|---|---|
| `` >`x,y,#color,texto `` | desde la esquina superior izquierda |
| `>cx,y,#color,texto` | desde el centro de la pantalla |
| `>texto` | apilado en la esquina superior izquierda |

El color es opcional. `@…@` pone valores en cualquier sitio, incluso en las
posiciones:

```stonescript rodar 40x6
var x
x = 15 + math.RoundToInt(math.Sin(time * 0.1) * 12)
>`@x@,1,#yellow,●
>c-4,0,#cyan,centrado
```

`>o`, `>h` y `>f` existen por el juego original (jugador y enemigo) y aquí usan el
centro de la pantalla.

- `\n` en el texto salta de línea.
- `#` en el texto es transparente; el espacio borra lo que hay detrás.
- Todo lo que va después de la última coma es texto, sin comillas.

## Rectángulos

```stonescript rodar 40x7
draw.Bg(0, 0, #1a1a3a, 40, 7)
draw.Box(2, 1, 16, 5, #ffd75f, 2)
draw.Box(21, 1, 16, 5, #7fd7ff, -3)
>`5,3,#ffffff,estilo 2
>`24,3,#ffffff,estilo -3
```

| Función | Hace |
|---|---|
| `draw.Bg(x, y, color)` | pinta el fondo de una celda |
| `draw.Bg(x, y, color, w, h)` | pinta el fondo de un rectángulo |
| `draw.Box(x, y, w, h, color, estilo)` | dibuja un marco |
| `draw.Clear()` | borra lo que ya se dibujó en este frame |
| `draw.GetSymbol(x, y)` | el carácter que había ahí en el frame anterior |

### Estilos de marco

```stonescript rodar 58x5
for i = 1..8
  draw.Box((i - 1) * 7 + 1, 1, 6, 3, #ffd75f, i)
  >`@(i - 1) * 7 + 3@,2,@i@
```

Un estilo negativo deja el centro transparente.

## Orden de las capas

De atrás adelante: `draw.Bg` y `draw.Box`, después los
[componentes](interface.md), después las impresiones. Dentro de cada capa, lo que
se dibuja después tapa lo anterior.

## Colores

| Forma | Ejemplo |
|---|---|
| hexadecimal | `#ff8800` o `#f80` |
| nombre | `#white` `#black` `#gray` `#red` `#green` `#blue` `#yellow` `#cyan` `#magenta` `#orange` `#purple` |
| arcoíris | `#rain`, o de `#rainFF` a `#rain00` con el brillo |

```stonescript rodar 40x4
>`2,0,#rainFF,Un arcoíris que se mueve
for x = 0..35
  draw.Bg(2 + x, 2, color.Lerp(#ff0055, #0088ff, x / 35.0))
```

`color` mezcla y convierte colores: mira
[Funciones nativas](funcoes-nativas.md#color).
