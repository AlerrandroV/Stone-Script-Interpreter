# Matemáticas para juegos

<!-- arte: matematica 7 -->

Además de las cuentas comunes, `math` tiene herramientas para animar, inventar
terrenos, medir distancias y girar cosas. Todo lo de esta página es solo de
`mindstone` y no existe en Stone Story. Lo básico está en
[Funciones nativas](funcoes-nativas.md#math).

## Animar con curvas

`math.Ease(nombre, t)` toma un `t` de 0 a 1 y devuelve el mismo camino con otro
ritmo. Compara la bola que va siempre igual con la que rebota al final:

```stonescript rodar 50x5
var t = (time % 60) / 60.0
var a = math.RoundToInt(t * 40)
var b = math.RoundToInt(math.Ease("outBounce", t) * 40)
>`@a@,1,#gray,o
>`@b@,3,#ffd75f,O
```

| Uso | Valor |
|---|---|
| `math.Ease(nombre, t)` | curva de animación; `t` se limita a 0–1 |
| `math.SmoothStep(a, b, x)` | sube de 0 a 1 entre `a` y `b`, suave en los extremos |
| `math.Bezier(puntos, t)` | curva del primer punto al último, atraída por los del medio |
| `math.Spline(puntos, t)` | curva que pasa por todos los puntos |

Las curvas son `linear`, e `in`, `out` o `inOut` seguidos de `Quad`, `Cubic`,
`Sine`, `Expo`, `Back`, `Elastic` o `Bounce`, como en `"inOutSine"`. `Back` y
`Elastic` pasan un poco de 0 o de 1 por el camino.

Los puntos de `Bezier` y `Spline` son números, o vectores del mismo tamaño:

```stonescript rodar 50x8
var t = (time % 90) / 90.0
var p = math.Spline([[2, 6], [15, 1], [30, 6], [46, 2]], t)
var x = math.RoundToInt(p[0])
var y = math.RoundToInt(p[1])
>`@x@,@y@,#a8e08a,*
```

## Seguir, y cambiar de rango

| Uso | Valor |
|---|---|
| `math.MoveTowards(actual, destino, paso)` | avanza hasta `paso` hacia el destino, sin pasarse |
| `math.InverseLerp(a, b, v)` | dónde está `v` entre `a` y `b`: 0 en `a`, 1 en `b` |
| `math.Remap(v, a, b, c, d)` | lleva `v` del rango `a`–`b` al rango `c`–`d` |
| `math.Mod(a, b)` | resto que nunca es negativo con `b` positivo: `math.Mod(-1, 10)` es `9` |
| `math.Fract(x)` | lo que pasa del entero de abajo |

`Remap` sirve para barras: `math.Remap(vida, 0, 80, 0, 20)` dice cuántas celdas de
una barra de 20 hay que encender.

## Ángulos

Los ángulos son en radianes. Las dos funciones eligen el camino más corto, para
que una torreta no dé la vuelta entera al pasar por cero:

| Uso | Valor |
|---|---|
| `math.DeltaAngle(a, b)` | cuánto girar de `a` a `b` |
| `math.LerpAngle(a, b, t)` | el ángulo entre los dos |

## Vectores

Un vector es una lista de números, como `[x, y]`. Las funciones devuelven listas
nuevas y nunca cambian las que reciben.

```stonescript rodar 50x9
var blanco = [40, 2]
var yo = [5, 6]
var direccion = math.Normalize(math.Sub(blanco, yo))
var disparo = math.Add(yo, math.Scale(direccion, time % 36))
var x = math.RoundToInt(disparo[0])
var y = math.RoundToInt(disparo[1])
>`5,6,#7fd7ff,A
>`40,2,#ff5f5f,X
>`@x@,@y@,#ffd75f,.
>`0,8,#gray,faltan @math.RoundToInt(math.Distance(disparo, blanco))@
```

| Uso | Valor |
|---|---|
| `math.Add(a, b)`, `math.Sub(a, b)`, `math.Scale(v, k)` | suma, resta, multiplicación por un número |
| `math.Length(v)`, `math.Normalize(v)` | el largo, y el vector con largo 1 |
| `math.Distance(a, b)`, `math.Distance(x1, y1, x2, y2)` | distancia; la segunda forma no crea listas |
| `math.Hypot(x, y)` | largo del vector `(x, y)` |
| `math.Dot(a, b)` | producto escalar |
| `math.Cross(a, b)` | producto vectorial: un número en 2D, un vector en 3D |
| `math.Angle(a, b)` | ángulo entre dos vectores, de 0 a π |
| `math.Rotate(v, ang)` | gira un vector 2D; en la pantalla, en el sentido del reloj |

## Ruido: terrenos y nubes

`rng` da números sin relación entre sí. `math.Noise`, en cambio, cambia poco a
poco de un punto a otro, lo que se parece a la naturaleza. Las mismas coordenadas
dan siempre el mismo valor, en cualquier sistema, así que no hace falta guardar el
mapa.

```stonescript rodar 50x9
for x = 0..49
  var n = 0
  n = math.Fractal((x + time * 0.5) * 0.06, 0.5, 4)
  var altura = 0
  altura = math.RoundToInt(4 - n * 6)
  draw.Box(x, altura, 1, 9 - altura, #3f7f4f, 1)
```

| Uso | Valor |
|---|---|
| `math.Noise(x, [y], [z])` | ruido suave entre -1 y 1 |
| `math.Fractal(x, y, octavas)` | suma de 1 a 16 ruidos, cada vez más finos, entre -1 y 1 |

Multiplica las coordenadas por un número pequeño: en los enteros, `Noise` siempre
es 0. Para otro mapa, súmales un número. El ejemplo [Isla](exemplos.md#isla) hace
así un mapa sin fin.

## Listas de números

| Uso | Valor |
|---|---|
| `math.Sum(lista)` | suma |
| `math.Mean(lista)`, `math.Median(lista)` | media y mediana |
| `math.Variance(lista)`, `math.StdDev(lista)` | varianza y desviación típica de la población |
| `math.Min(lista)`, `math.Max(lista)` | el menor y el mayor |

## Matrices

Una matriz es una lista de filas: `[[1, 0], [0, 1]]`.

| Uso | Valor |
|---|---|
| `math.Identity(n)` | matriz identidad, de 1 a 256 |
| `math.MatMul(a, b)` | producto; si `b` es un vector, el resultado también |
| `math.Transpose(m)`, `math.Det(m)` | traspuesta y determinante |
| `math.Inverse(m)` | la inversa, o `null` si no existe |

## Enteros y funciones hiperbólicas

| Uso | Valor |
|---|---|
| `math.Gcd(a, b)`, `math.Lcm(a, b)` | máximo común divisor y mínimo común múltiplo |
| `math.IsPrime(n)` | `true` si `n` es primo |
| `math.Sinh(x)`, `math.Cosh(x)`, `math.Tanh(x)` | hiperbólicas |
| `math.Asinh(x)`, `math.Acosh(x)`, `math.Atanh(x)` | sus inversas |

## Errores y Lua

Un texto o `null` en una lista de números, tamaños que no coinciden, una lista
vacía y una curva desconocida son [errores de ejecución](erros.md). `Sum` de una
lista vacía es 0.

En [Lua](lua.md), usa `stone.math.Dot({1, 2}, {3, 4})`.
