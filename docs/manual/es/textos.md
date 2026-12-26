# Textos y ASCII

## Textos

Los textos van entre comillas. `+` los une, y `@…@` pone un valor dentro de una
[impresión](desenho.md#impresiones):

```stonescript rodar 40x4
var nombre = "Ana"
var frase = "¡Hola, " + nombre + "!"
>`1,1,@frase@ (@string.Size(frase)@ letras)
```

Las posiciones empiezan en 0 y cuentan letras, no bytes: `string.Size("maíz")`
es 4.

| Necesito | Uso |
|---|---|
| un trozo | `string.Sub(s, 2, 3)`: 3 letras desde la posición 2 |
| buscar | `string.IndexOf(s, "x")`: la posición, o `-1` |
| separar | `string.Split("a,b", ",")`: `[a, b]` |
| juntar | `string.Join("-", [1, 2])`: `"1-2"` |
| comparar exactamente | `string.Equals(a, b)` |
| partir en líneas | `string.Break(s, 20)` |

Todas están en [Funciones nativas](funcoes-nativas.md#string).

## Comillas y saltos de línea

No hay códigos de escape entre las comillas: `\"` no funciona. En las impresiones
y en los textos de `ui`, los dos caracteres `\n` saltan de línea al dibujar.

Para guardar comillas o un salto de línea de verdad en una variable, usa un
bloque `ascii`:

```stonescript rodar 40x4
var COMILLA = ascii
"
asciiend
>`1,1,Ella dijo @COMILLA@hola@COMILLA@.
```

## Bloques ascii

Entre `ascii` y `asciiend` todo es texto, con sus espacios y líneas:

```stonescript rodar 40x7
var gato = ascii
 /\_/\
( o.o )
 > ^ <
asciiend
>`@time / 4 % 40@,2,#ffd75f,@gato@
```

`#` dentro del dibujo es **transparente**: deja ver lo que hay detrás. El espacio
borra lo que hay detrás.

Varias figuras en una lista usan `^` para continuar la línea:

```stonescript rodar 40x5
var cuadros = [ascii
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
>`4,1,@cuadros[time / 10 % 2]@
```

Para animaciones más grandes, mira [Animación y escenarios](animacao.md).
