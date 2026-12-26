# Mouse e toque

## Mouse

```stonescript rodar 40x8
?mouse.present
  >`@mouse.x@,@mouse.y@,#ffd75f,+
var clique = [20, 4]
?mouse.Pressed()
  clique = [mouse.x, mouse.y]
>`@clique[0]@,@clique[1]@,#red,X
>`0,0,#gray,Clique em algum lugar
```

| Uso | Valor |
|---|---|
| `mouse.x`, `mouse.y` | a célula sob o ponteiro, ou `-1` antes do primeiro movimento |
| `mouse.Down(botão)` | `true` enquanto está apertado |
| `mouse.Pressed(botão)`, `mouse.Released(botão)` | só no frame em que mudou |
| `mouse.wheel` | giro da roda neste frame; para cima é positivo |
| `mouse.In(x, y, w, h)` | se o ponteiro está no retângulo |
| `mouse.present` | se já houve algum evento de mouse |

Botões: `left` (o padrão), `right` e `middle`.

Funciona nos terminais modernos, na janela, no Android com mouse e no
navegador. No tmux, ligue com `set -g mouse on`.

## Toque

Cada dedo recebe um número de 0 a 9 enquanto está na tela:

| Uso | Valor |
|---|---|
| `touch.Down(i)`, `touch.Pressed(i)`, `touch.Released(i)` | como no mouse; sem `i`, qualquer dedo |
| `touch.x`, `touch.y` | o primeiro dedo, ou o último toque |
| `touch.X(i)`, `touch.Y(i)` | onde está o dedo `i` |
| `touch.StartX(i)`, `touch.StartY(i)` | onde ele encostou |
| `touch.count` | quantos dedos há |
| `touch.In(x, y, w, h)` | se há um dedo no retângulo agora |
| `touch.PressedIn(x, y, w, h)` | se um dedo encostou ali neste frame |

O botão esquerdo do mouse também conta como o dedo 0. Um jogo feito para toque
funciona no computador sem mudar nada:

```stonescript rodar 40x6
var pontos = 0
?touch.PressedIn(12, 1, 16, 4)
  pontos++
draw.Box(12, 1, 16, 4, #7fd7ff, 3)
>`15,2,Toque aqui
>`15,3,#ffd75f,@pontos@
```

Para botões prontos, use a [ui](interface.md).

## Ponteiro único

`input.x` e `input.y` são a posição do mouse ou do último toque, o que vier por
último. Existem também no jogo original.

## Analógico virtual

`touch.StartX` diz onde o dedo encostou, e a distância até ele é a direção:

```stonescript
var dx = 0
dx = 0
?touch.Down(0)
  dx = math.Clamp(touch.X(0) - touch.StartX(0), -5, 5)
```
