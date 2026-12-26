# Bucles

<!-- arte: lacos 7 -->

## Contar

`for i = a..b` repite el bloque con `i` yendo de `a` a `b`, **los dos
incluidos**:

```stonescript rodar 40x4
for i = 1..5
  >`@i * 4@,1,#a8e08a,@i@
```

Si `a` es mayor que `b`, la cuenta baja:

```stonescript rodar 40x4
for i = 5..1
  >`@(5 - i) * 4@,1,#ff875f,@i@
```

> [!WARNING]
> Como baja solo, `for i = 0..lista.Count() - 1` con la lista vacía se ejecuta con
> `0` y `-1`. Comprueba antes si hay elementos, o recorre la lista directamente.

## Recorrer una lista

```stonescript rodar 40x5
var y
y = 0
for fruta : [manzana, "pera", uva]
  >`2,@y@,@fruta@
  y++
```

No añadas ni quites elementos mientras recorres la lista.

## Salir y saltar

`break` termina el bucle, y `continue` salta a la próxima vuelta:

```stonescript rodar 40x4
for i = 1..10
  ?i % 2 = 0
    continue
  ?i > 7
    break
  >`@i * 3@,1,@i@
```

Los dos valen para el bucle más interno.

## Bucles dentro de bucles

```stonescript rodar 40x6
for y = 0..5
  for x = 0..39
    ?(x + y + time / 6) % 4 = 0
      >`@x@,@y@,#7fd7ff,░
```

## ¿Repetir para siempre?

No hace falta: el [script entero](frames.md) ya se repite en cada frame. Un bucle
sin fin congelaría la pantalla.
