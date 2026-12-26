# Math for games

<!-- arte: matematica 7 -->

Besides ordinary arithmetic, `math` has tools to animate, make up terrain,
measure distances and rotate things. Everything on this page belongs to
`mindstone` only and does not exist in Stone Story. The basics are in
[Native functions](funcoes-nativas.md#math).

## Animating with curves

`math.Ease(name, t)` takes a `t` from 0 to 1 and gives back the same path with
another rhythm. Compare the ball that moves evenly with the one that bounces at
the end:

```stonescript rodar 50x5
var t = (time % 60) / 60.0
var a = math.RoundToInt(t * 40)
var b = math.RoundToInt(math.Ease("outBounce", t) * 40)
>`@a@,1,#gray,o
>`@b@,3,#ffd75f,O
```

| Use | Value |
|---|---|
| `math.Ease(name, t)` | an animation curve; `t` is limited to 0–1 |
| `math.SmoothStep(a, b, x)` | rises from 0 to 1 between `a` and `b`, smooth at the ends |
| `math.Bezier(points, t)` | curve from the first point to the last, pulled by the ones in between |
| `math.Spline(points, t)` | curve that goes through every point |

The curves are `linear`, and `in`, `out` or `inOut` followed by `Quad`, `Cubic`,
`Sine`, `Expo`, `Back`, `Elastic` or `Bounce`, as in `"inOutSine"`. `Back` and
`Elastic` go a little past 0 or 1 on the way.

The points of `Bezier` and `Spline` are numbers, or vectors of the same size:

```stonescript rodar 50x8
var t = (time % 90) / 90.0
var p = math.Spline([[2, 6], [15, 1], [30, 6], [46, 2]], t)
var x = math.RoundToInt(p[0])
var y = math.RoundToInt(p[1])
>`@x@,@y@,#a8e08a,*
```

## Following, and changing range

| Use | Value |
|---|---|
| `math.MoveTowards(current, target, step)` | moves up to `step` towards the target, without going past it |
| `math.InverseLerp(a, b, v)` | where `v` is between `a` and `b`: 0 at `a`, 1 at `b` |
| `math.Remap(v, a, b, c, d)` | takes `v` from the range `a`–`b` to the range `c`–`d` |
| `math.Mod(a, b)` | remainder that is never negative with a positive `b`: `math.Mod(-1, 10)` is `9` |
| `math.Fract(x)` | what goes past the integer below |

`Remap` is good for bars: `math.Remap(life, 0, 80, 0, 20)` tells how many cells
of a 20-cell bar to light.

## Angles

Angles are in radians. Both functions choose the shortest way, so that a turret
does not spin all the way around when it goes past zero:

| Use | Value |
|---|---|
| `math.DeltaAngle(a, b)` | how much to turn from `a` to `b` |
| `math.LerpAngle(a, b, t)` | the angle between the two |

## Vectors

A vector is a list of numbers, such as `[x, y]`. The functions give back new
lists and never change the ones they receive.

```stonescript rodar 50x9
var target = [40, 2]
var me = [5, 6]
var direction = math.Normalize(math.Sub(target, me))
var shot = math.Add(me, math.Scale(direction, time % 36))
var x = math.RoundToInt(shot[0])
var y = math.RoundToInt(shot[1])
>`5,6,#7fd7ff,A
>`40,2,#ff5f5f,X
>`@x@,@y@,#ffd75f,.
>`0,8,#gray,@math.RoundToInt(math.Distance(shot, target))@ to go
```

| Use | Value |
|---|---|
| `math.Add(a, b)`, `math.Sub(a, b)`, `math.Scale(v, k)` | sum, difference, multiplication by a number |
| `math.Length(v)`, `math.Normalize(v)` | the length, and the vector with length 1 |
| `math.Distance(a, b)`, `math.Distance(x1, y1, x2, y2)` | distance; the second form creates no lists |
| `math.Hypot(x, y)` | length of the vector `(x, y)` |
| `math.Dot(a, b)` | dot product |
| `math.Cross(a, b)` | cross product: a number in 2D, a vector in 3D |
| `math.Angle(a, b)` | angle between two vectors, from 0 to π |
| `math.Rotate(v, ang)` | rotates a 2D vector; on the screen, clockwise |

## Noise: terrain and clouds

`rng` gives unrelated numbers. `math.Noise`, instead, changes little by little
from one point to the next, which looks like nature. The same coordinates always
give the same value, on any system, so a map does not need to be saved.

```stonescript rodar 50x9
for x = 0..49
  var n = 0
  n = math.Fractal((x + time * 0.5) * 0.06, 0.5, 4)
  var height = 0
  height = math.RoundToInt(4 - n * 6)
  draw.Box(x, height, 1, 9 - height, #3f7f4f, 1)
```

| Use | Value |
|---|---|
| `math.Noise(x, [y], [z])` | smooth noise between -1 and 1 |
| `math.Fractal(x, y, octaves)` | sum of 1 to 16 noises, finer and finer, between -1 and 1 |

Multiply the coordinates by a small number: at integers, `Noise` is always 0.
For another map, add a number to them. The [isle](exemplos.md#isle) example makes
an endless map this way.

## Lists of numbers

| Use | Value |
|---|---|
| `math.Sum(list)` | sum |
| `math.Mean(list)`, `math.Median(list)` | mean and median |
| `math.Variance(list)`, `math.StdDev(list)` | population variance and standard deviation |
| `math.Min(list)`, `math.Max(list)` | smallest and largest |

## Matrices

A matrix is a list of rows: `[[1, 0], [0, 1]]`.

| Use | Value |
|---|---|
| `math.Identity(n)` | identity matrix, from 1 to 256 |
| `math.MatMul(a, b)` | product; if `b` is a vector, so is the result |
| `math.Transpose(m)`, `math.Det(m)` | transpose and determinant |
| `math.Inverse(m)` | the inverse, or `null` if there is none |

## Integers and hyperbolic functions

| Use | Value |
|---|---|
| `math.Gcd(a, b)`, `math.Lcm(a, b)` | greatest common divisor and least common multiple |
| `math.IsPrime(n)` | `true` if `n` is prime |
| `math.Sinh(x)`, `math.Cosh(x)`, `math.Tanh(x)` | hyperbolic functions |
| `math.Asinh(x)`, `math.Acosh(x)`, `math.Atanh(x)` | their inverses |

## Errors and Lua

A text or `null` in a list of numbers, sizes that do not match, an empty list
and an unknown curve are [runtime errors](erros.md). `Sum` of an empty list is
0.

In [Lua](lua.md), use `stone.math.Dot({1, 2}, {3, 4})`.
