# Condiciones

<!-- arte: decisao 7 -->

`?` prueba una condición. Las líneas con más sangría se ejecutan si es verdadera:

```stonescript rodar 40x4
var vida
vida = 100 - time % 100
?vida > 50
  >`1,1,#a8e08a,Todo bien: @vida@
:?vida > 20
  >`1,1,#ffd75f,Cuidado: @vida@
:
  >`1,1,#red,Peligro: @vida@
```

| Forma | Se lee |
|---|---|
| `?a` | si `a` |
| `:?b` | si no, si `b` |
| `:` | si no |

`:?` y `:` van con la misma sangría que el `?`.

## Juntar condiciones

```stonescript rodar 40x4
var x
x = time / 3 % 40
?x > 10 & x < 30
  >`1,2,#a8e08a,dentro
?x <= 10 | x >= 30
  >`1,2,#ff875f,fuera
>`@x@,1,●
```

`&` es "y", `|` es "o", y `!` delante niega: `?!vivo`.

## Sangría

La sangría define el bloque. Usa siempre el mismo número de espacios por nivel
(lo habitual son dos). Los tabuladores también sirven, pero no los mezcles.

## Líneas largas

Una línea que empieza con `^` continúa la anterior:

```stonescript
var x = 5
?x > 1 &
^ x < 10 &
^ x ! 7
  >funcionó
```

## Comentarios

```stonescript
// hasta el final de la línea
/* o un bloque,
   en varias líneas */
```
