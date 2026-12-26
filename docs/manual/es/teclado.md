# Teclado y mando

<!-- arte: teclado 7 -->

## Acciones: key

`key` funciona como en el juego original: un texto con las acciones activas.
Sirve para el teclado y el mando a la vez.

| Acción | Teclado | Mando |
|---|---|---|
| `left` `right` `up` `down` | flechas o WASD | cruceta o palanca |
| `primary` | Enter o Espacio | A / ✕ |
| `back` | X | B / ○ |
| `ability1` `ability2` | Q, E | X, Y / □, △ |
| `bumpL` `bumpR` | Z, C | L1, R1 |

```stonescript rodar 40x5
var x = 20
?key = left
  x--
?key = right
  x++
?key = primaryBegin
  x = 20
>`@x@,2,#ffd75f,@
>`1,0,#gray,key: @key@
```

`leftBegin` aparece solo en el frame en que la tecla bajó, y `leftEnd` en el que
subió.

## Teclas: keyboard

Para leer cualquier tecla (no existe en el juego original):

| Uso | Valor |
|---|---|
| `keyboard.Down(tecla)` | `true` mientras está pulsada |
| `keyboard.Pressed(tecla)` | solo en el frame en que bajó |
| `keyboard.Released(tecla)` | solo en el frame en que subió |
| `keyboard.Held()` | lista de las teclas pulsadas |
| `keyboard.text` | lo que se escribió en este frame, con acentos |

```stonescript rodar 40x5
>`1,1,Pulsadas: @keyboard.Held()@
var ultimo = ""
?string.Size(keyboard.text) > 0
  ultimo = keyboard.text
>`1,2,Último texto: @ultimo@
```

Nombres: de `a` a `z`, de `0` a `9`, `space`, `enter`, `tab`, `backspace`,
`delete`, `escape`, `up`, `down`, `left`, `right`, `shift`, `ctrl`, `alt`, de `f1`
a `f12`, `home`, `end`, `pageup`, `pagedown`, `insert`, de `numpad0` a `numpad9`,
y la puntuación: `minus`, `equals`, `comma`, `period`, `slash`, `semicolon`,
`apostrophe`, `grave`, `leftbracket`, `rightbracket`, `backslash`.

> [!NOTE]
> Esc cierra el juego en la terminal, en la ventana y en Android, así que no llega
> al script. En el navegador sí llega.

### Soltar teclas en la terminal

Las terminales comunes no avisan cuando una tecla sube. `mindstone` obtiene el
momento exacto en kitty, WezTerm, foot, Ghostty y en Windows. En las demás, se
estima por la repetición de la tecla. En la ventana (`--window`) siempre es
exacto.

## Mandos: gamepad

Hasta 4 mandos, en la ventana, en Android y en el navegador. El índice `i` va de 0
a 3 y se puede omitir.

| Uso | Valor |
|---|---|
| `gamepad.Down(boton, i)` | `true` mientras está pulsado |
| `gamepad.Pressed(boton, i)`, `gamepad.Released(boton, i)` | solo en el frame en que cambió |
| `gamepad.Held(i)` | lista de los botones pulsados |
| `gamepad.lx`, `gamepad.ly`, `gamepad.rx`, `gamepad.ry` | palancas, de -1 a 1; abajo es positivo |
| `gamepad.l2`, `gamepad.r2` | gatillos, de 0 a 1 |
| `gamepad.Axis(eje, i)` | un eje de cualquier mando |
| `gamepad.connected`, `gamepad.count` | si hay mando, y cuántos |
| `gamepad.name`, `gamepad.Name(i)`, `gamepad.IsConnected(i)` | nombre y conexión |

Botones: `a` `b` `x` `y` (o `cross` `circle` `square` `triangle`), `l1` `r1` `l2`
`r2` `l3` `r3`, `start` (`options`), `select` (`share`), `home` (`ps`) y `up`
`down` `left` `right`. El botón `home` sale del juego, salvo en el navegador.
