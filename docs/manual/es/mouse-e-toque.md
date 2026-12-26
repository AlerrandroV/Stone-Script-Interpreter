# Ratón y toque

## Ratón

```stonescript rodar 40x8
?mouse.present
  >`@mouse.x@,@mouse.y@,#ffd75f,+
var clic = [20, 4]
?mouse.Pressed()
  clic = [mouse.x, mouse.y]
>`@clic[0]@,@clic[1]@,#red,X
>`0,0,#gray,Haz clic en algún sitio
```

| Uso | Valor |
|---|---|
| `mouse.x`, `mouse.y` | la celda bajo el puntero, o `-1` antes del primer movimiento |
| `mouse.Down(boton)` | `true` mientras está pulsado |
| `mouse.Pressed(boton)`, `mouse.Released(boton)` | solo en el frame en que cambió |
| `mouse.wheel` | giro de la rueda en este frame; hacia arriba es positivo |
| `mouse.In(x, y, w, h)` | si el puntero está en el rectángulo |
| `mouse.present` | si ya hubo algún evento de ratón |

Botones: `left` (el predeterminado), `right` y `middle`.

Funciona en terminales modernas, en la ventana, en Android con ratón y en el
navegador. En tmux, actívalo con `set -g mouse on`.

## Toque

Cada dedo recibe un número de 0 a 9 mientras está en la pantalla:

| Uso | Valor |
|---|---|
| `touch.Down(i)`, `touch.Pressed(i)`, `touch.Released(i)` | como en el ratón; sin `i`, cualquier dedo |
| `touch.x`, `touch.y` | el primer dedo, o el último toque |
| `touch.X(i)`, `touch.Y(i)` | dónde está el dedo `i` |
| `touch.StartX(i)`, `touch.StartY(i)` | dónde se apoyó |
| `touch.count` | cuántos dedos hay |
| `touch.In(x, y, w, h)` | si hay un dedo en el rectángulo ahora |
| `touch.PressedIn(x, y, w, h)` | si un dedo se apoyó ahí en este frame |

El botón izquierdo del ratón también cuenta como el dedo 0. Un juego hecho para
el toque funciona en el ordenador sin cambiar nada:

```stonescript rodar 40x6
var puntos = 0
?touch.PressedIn(12, 1, 16, 4)
  puntos++
draw.Box(12, 1, 16, 4, #7fd7ff, 3)
>`15,2,Toca aquí
>`15,3,#ffd75f,@puntos@
```

Para botones ya hechos, usa [ui](interface.md).

## Un solo puntero

`input.x` e `input.y` son la posición del ratón o del último toque, lo que haya
ocurrido más tarde. También existen en el juego original.

## Palanca virtual

`touch.StartX` dice dónde se apoyó el dedo, y la distancia hasta allí es la
dirección:

```stonescript
var dx = 0
dx = 0
?touch.Down(0)
  dx = math.Clamp(touch.X(0) - touch.StartX(0), -5, 5)
```
