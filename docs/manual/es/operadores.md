# Operadores

## Aritmética

| Operador | Hace | Ejemplo |
|---|---|---|
| `+` | suma, o une textos | `2 + 3` da `5`; `"a" + 1` da `"a1"` |
| `-` | resta | `2 - 3` da `-1` |
| `*` | multiplica | `2 * 3` da `6` |
| `/` | divide | `7 / 2` da `3`; `7 / 2.0` da `3.5` |
| `%` | resto | `7 % 3` da `1` |

Entre dos enteros, la división **redondea hacia abajo**: `-5 / 2` da `-3`. Si uno
de los lados tiene decimales, el resultado también. Dividir por cero es un error.

`+` une de izquierda a derecha: `1 + 2 + " x"` da `"3 x"`, y `"x " + 1 + 2` da
`"x 12"`.

## Comparaciones

| Operador | Entre números | Entre textos |
|---|---|---|
| `=` | igual | el de la izquierda **contiene** el de la derecha |
| `!` | distinto | no contiene |
| `<` `>` `<=` `>=` | orden | orden alfabético |

Entre textos, `=` ignora mayúsculas y minúsculas y busca uno dentro del otro:

```stonescript rodar 40x5
var lugar = "Cueva de Hielo"
?lugar = hielo
  >`1,1,#a8e08a,"hielo" está en el nombre
?!string.Equals(lugar, hielo)
  >`1,2,#d7afff,pero no es igual a "hielo"
```

Para la igualdad exacta, usa `string.Equals(a, b)`.

> [!WARNING]
> Todo texto contiene el texto vacío: `?nombre = ""` siempre es verdadero. Para
> saber si un texto está vacío, usa `?string.Size(nombre) = 0`.

`=` al principio de una línea es una asignación; en cualquier otro lugar es una
comparación. Así, `var llena = vida = 100` guarda `true` o `false`.

## Lógica

| Operador | Significa |
|---|---|
| `&` | y |
| `\|` | o |
| `!` antes del valor | no |

El lado derecho solo se calcula si hace falta.

## Orden

De lo que se calcula primero a lo último:

1. `.` `[]` `()`
2. `!` y `-` antes del valor
3. `*` `/` `%`
4. `+` `-`
5. `=` `!` `<` `>` `<=` `>=`
6. `&`
7. `|`

Los paréntesis cambian el orden. `a < b < c` es un error: escribe
`a < b & b < c`.
