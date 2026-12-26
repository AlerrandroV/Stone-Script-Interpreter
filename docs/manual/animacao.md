# Animação e palcos

## Animação na mão

Um desenho muda com `time`. É o jeito mais simples:

```stonescript rodar 40x4
var giro = ["|", "/", "-", "\"]
>`2,1,#ffd75f,@giro[time / 5 % 4]@ carregando
```

Funções de seno dão movimento suave:

```stonescript rodar 40x7
for x = 0..39
  var y = 0
  y = 3 + math.RoundToInt(math.Sin(x * 0.3 + time * 0.1) * 2.5)
  >`@x@,@y@,#7fd7ff,~
```

## Folha de quadros: ui.AddAnim

Para figuras desenhadas quadro a quadro, separe os quadros com `%%`:

```stonescript rodar 40x7
var folha = ascii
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
  var a = ui.AddAnim(folha)
  a.duration = 45
  a.loop = true
  a.color = #ffd75f
  a.Play()
```

A animação começa com `a.Play()`, ou sozinha com `a.playOnStart = true`.
`duration` é a duração da volta inteira, em frames. `a.Pause()`, `a.Play()` e
`a.Stop()` controlam a animação, e `flipX` a espelha. `#` é transparente.

## Pintar células: ui.AddCanvas

Um canvas guarda o que foi pintado, ao contrário da tela, que é apagada a cada
frame:

```stonescript rodar 40x8
var c
?loc.begin
  c = ui.AddCanvas()
  c.w = 40
  c.h = 8
c.Set(rng % 40, rng % 8, color.Random(), "█")
```

## Palcos: ui.AddStage

Um palco roda **outro script** dentro de um retângulo, isolado: ele tem as
próprias variáveis, a própria tela e o storage só em memória. As animações e
os exemplos deste manual são palcos.

```stonescript rodar 40x9
var codigo = ascii
draw.Bg(0, 0, #202040, screen.w, screen.h)
>`@time / 3 % screen.w@,2,#ffd75f,●
>`1,0,outro script
asciiend
?loc.begin
  var p = ui.AddStage(codigo)
  p.w = 24
  p.h = 5
```

- `screen.w` e `screen.h` do palco são o tamanho dele.
- Só roda enquanto está visível. `p.paused = true` congela, e `p.Restart()`
  recomeça.
- Recebe o teclado depois de um clique; Esc devolve.
- Um erro aparece na última linha do palco e em `p.error`, sem parar o jogo de
  fora.
- Palcos podem ter palcos dentro, até 3 níveis.

Para carregar um arquivo, use `ui.AddStage(file.Read("cena.ss"))`.
