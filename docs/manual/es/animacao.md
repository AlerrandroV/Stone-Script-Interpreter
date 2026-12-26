# Animación y escenarios

## Animación a mano

Un dibujo cambia con `time`. Es la forma más simple:

```stonescript rodar 40x4
var giro = ["|", "/", "-", "\"]
>`2,1,#ffd75f,@giro[time / 5 % 4]@ cargando
```

Las funciones de seno dan movimientos suaves:

```stonescript rodar 40x7
for x = 0..39
  var y = 0
  y = 3 + math.RoundToInt(math.Sin(x * 0.3 + time * 0.1) * 2.5)
  >`@x@,@y@,#7fd7ff,~
```

## Hoja de cuadros: ui.AddAnim

Para figuras dibujadas cuadro a cuadro, separa los cuadros con `%%`:

```stonescript rodar 40x7
var hoja = ascii
 o
/|\
/ \
%%
\o/
 |
/ \
%%
\o
 |\
/ \
asciiend
?loc.begin
  var a = ui.AddAnim(hoja)
  a.duration = 45
  a.loop = true
  a.color = #ffd75f
  a.Play()
```

La animación empieza con `a.Play()`, o sola con `a.playOnStart = true`.
`duration` es la duración de la vuelta entera, en frames. `a.Pause()`, `a.Play()`
y `a.Stop()` la controlan, y `flipX` la refleja. `#` es transparente.

## Pintar celdas: ui.AddCanvas

Un lienzo guarda lo que se pintó, a diferencia de la pantalla, que se limpia en
cada frame:

```stonescript rodar 40x8
var c
?loc.begin
  c = ui.AddCanvas()
  c.w = 40
  c.h = 8
c.Set(rng % 40, rng % 8, color.Random(), "█")
```

## Escenarios: ui.AddStage

Un escenario ejecuta **otro script** dentro de un rectángulo, aislado: tiene sus
propias variables, su propia pantalla y un storage solo en memoria. Las
animaciones y los ejemplos de este manual son escenarios.

```stonescript rodar 40x9
var codigo = ascii
draw.Bg(0, 0, #202040, screen.w, screen.h)
>`@time / 3 % screen.w@,2,#ffd75f,●
>`1,0,otro script
asciiend
?loc.begin
  var p = ui.AddStage(codigo)
  p.w = 24
  p.h = 5
```

- `screen.w` y `screen.h` del escenario son su propio tamaño.
- Solo se ejecuta mientras es visible. `p.paused = true` lo congela, y
  `p.Restart()` lo empieza de nuevo.
- Recibe el teclado después de un clic; Esc lo devuelve.
- Un error aparece en la última línea del escenario y en `p.error`, sin parar el
  juego de fuera.
- Los escenarios pueden tener escenarios dentro, hasta 3 niveles.

Para cargar un archivo, usa `ui.AddStage(file.Read("escena.ss"))`.
