# Cómo se ejecuta un script

<!-- arte: frames 7 -->

Un script de StoneScript se ejecuta **entero, de arriba abajo, una vez por
frame**. No hay que escribir un bucle principal: `mindstone` repite el archivo 30
veces por segundo (o lo que diga [`config.fps`](configuracao.md#config)) y muestra
el resultado.

En cada frame:

1. se limpia la pantalla;
2. se leen el teclado, el ratón y los toques;
3. el script se ejecuta de principio a fin;
4. aparece lo que dibujó.

## Qué se conserva entre los frames

Las variables se conservan. `var` da el valor inicial solo la **primera vez** que
se ejecuta la línea:

```stonescript rodar 40x3
var contador = 0
contador++
>`1,1,Este script se ejecutó @contador@ veces
```

Sin esta regla, `contador` volvería a cero en cada frame.

> [!WARNING]
> La regla también vale dentro de un `for` o de un `?` que esté fuera de una
> función: `var suma = 0` allí la pone a cero una sola vez. Para hacerlo en cada
> frame, declárala en una línea y asígnala en otra. Dentro de una
> [función](funcoes.md), `var` vuelve a empezar en cada llamada.

```stonescript rodar 40x3
var suma
suma = 0
for i = 1..4
  suma = suma + i
>`1,1,La suma es siempre @suma@
```

## Ejecutar algo solo una vez

`loc.begin` es verdadero solo en el primer frame. Es el lugar para preparar el
juego:

```stonescript rodar 40x3
var estrellas = []
?loc.begin
  for i = 1..12
    estrellas.Add([rng % 40, rng % 3])
for e : estrellas
  >`@e[0]@,@e[1]@,#ffd75f,*
```

## Contar el tiempo

`time` cuenta los frames desde el inicio. Con `%` puedes actuar de vez en cuando:

```stonescript rodar 40x3
?time % 30 < 15
  >`1,1,#red,● GRABANDO
```

A 30 frames por segundo, `time / 30` es el número de segundos transcurridos.

Una variable puede guardar el valor de un frame concreto. La diferencia dice hace
cuánto fue:

```stonescript rodar 40x3
var inicio = 0
?time - inicio >= 60
  inicio = time
>`1,1,Vuelve a empezar cada 60 frames: @time - inicio@
```

## El final

`loc.Leave()` termina el juego. Esc también sale, salvo en el navegador, donde la
tecla la recibe el script.
