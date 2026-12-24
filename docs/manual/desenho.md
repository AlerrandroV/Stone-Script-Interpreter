# Desenho e cores

<!-- arte: desenho 7 -->

A tela é uma grade de caracteres. A coluna 0 fica à esquerda e a linha 0 em
cima. Ela é apagada a cada frame, então desenhe tudo de novo sempre.

## Prints

| Forma | Onde escreve |
|---|---|
| `` >`x,y,#cor,texto `` | a partir do canto superior esquerdo |
| `>cx,y,#cor,texto` | a partir do centro da tela |
| `>texto` | empilhado no canto superior esquerdo |

A cor é opcional. `@…@` coloca valores em qualquer parte, até nas posições:

```stonescript rodar 40x6
var x
x = 15 + math.RoundToInt(math.Sin(time * 0.1) * 12)
>`@x@,1,#yellow,●
>c-4,0,#cyan,no centro
```

`>o`, `>h` e `>f` existem para o jogo original (jogador e inimigo) e aqui usam
o centro da tela.

- `\n` no texto quebra a linha.
- `#` no texto é transparente; um espaço apaga o que está atrás.
- Tudo depois da última vírgula é texto, sem aspas.

## Retângulos

```stonescript rodar 40x7
draw.Bg(0, 0, #1a1a3a, 40, 7)
draw.Box(2, 1, 16, 5, #ffd75f, 2)
draw.Box(21, 1, 16, 5, #7fd7ff, -3)
>`5,3,#ffffff,estilo 2
>`24,3,#ffffff,estilo -3
```

| Função | Faz |
|---|---|
| `draw.Bg(x, y, cor)` | pinta o fundo de uma célula |
| `draw.Bg(x, y, cor, w, h)` | pinta o fundo de um retângulo |
| `draw.Box(x, y, w, h, cor, estilo)` | desenha uma moldura |
| `draw.Clear()` | apaga o que já foi desenhado neste frame |
| `draw.GetSymbol(x, y)` | o caractere que estava ali no frame anterior |

### Estilos de moldura

```stonescript rodar 58x5
for i = 1..8
  draw.Box((i - 1) * 7 + 1, 1, 6, 3, #ffd75f, i)
  >`@(i - 1) * 7 + 3@,2,@i@
```

Um estilo negativo deixa o centro transparente.

## Ordem das camadas

De trás para a frente: `draw.Bg` e `draw.Box`, depois os
[componentes](interface.md), depois os prints. Dentro de cada camada, o que é
desenhado depois cobre o que veio antes.

## Cores

| Forma | Exemplo |
|---|---|
| hexadecimal | `#ff8800` ou `#f80` |
| nome | `#white` `#black` `#gray` `#red` `#green` `#blue` `#yellow` `#cyan` `#magenta` `#orange` `#purple` |
| arco-íris | `#rain`, ou `#rainFF` a `#rain00` com o brilho |

```stonescript rodar 40x4
>`2,0,#rainFF,Um arco-íris que anda
for x = 0..35
  draw.Bg(2 + x, 2, color.Lerp(#ff0055, #0088ff, x / 35.0))
```

`color` mistura e converte cores: veja
[Funções nativas](funcoes-nativas.md#color).
