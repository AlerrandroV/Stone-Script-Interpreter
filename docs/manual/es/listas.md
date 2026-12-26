# Listas

Una lista (array) guarda varios valores en orden. La primera posición es la 0:

```stonescript rodar 40x5
var items = [espada, escudo]
?loc.begin
  items.Add("poción")
>`1,1,Primero: @items[0]@
>`1,2,Son @items.Count()@: @items@
```

Una lista puede mezclar tipos y tener otras listas: `[[1, 2], [3, 4]]`. La
declaración puede ocupar varias líneas dentro de los corchetes.

## Funciones

| Uso | Hace |
|---|---|
| `a[i]` | lee la posición `i`; fuera de la lista es un error |
| `a[i] = v` o `a.Emplace(i, v)` | cambia el valor |
| `a.Add(v)` | añade al final |
| `a.Insert(i, v)` | inserta en la posición `i` |
| `a.RemoveAt(i)` | quita el valor y lo devuelve |
| `a.Clear()` | la vacía |
| `a.Count()` | cuántos elementos hay |
| `a.Contains(v)` | `true` si `v` está en la lista |
| `a.IndexOf(v)` | la posición de `v`, o `-1` |
| `a.Sort()` | ordena de menor a mayor |

`Contains` e `IndexOf` comparan exactamente, a diferencia de `=` entre textos.

## Un enjambre de cosas

El uso más común en los juegos es una lista de objetos sencillos, cada uno una
lista `[x, y, velocidad]`:

```stonescript rodar 40x8
var gotas = []
?loc.begin
  for i = 1..20
    gotas.Add([rng % 40, rng % 8, 1 + rng % 3])
for g : gotas
  ?time % (5 - g[2]) = 0
    g[1] = (g[1] + 1) % 8
  >`@g[0]@,@g[1]@,#7fd7ff,|
```

## Quitar mientras recorres

Ve del final al principio, para que no cambien las posiciones que faltan:

```stonescript
var disparos = [3, 50, 12]
?disparos.Count() > 0
  for i = disparos.Count() - 1 .. 0
    ?disparos[i] > 40
      disparos.RemoveAt(i)
```

## Referencias

`b = a` no copia la lista: las dos son la misma. Para copiarla, crea otra y añade
los elementos uno a uno.
