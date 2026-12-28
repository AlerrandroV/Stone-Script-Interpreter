# Imagens

<!-- arte: imagem 7 -->

O MindStone transforma uma imagem em código que a desenha com caracteres. Cada
caractere mostra um bloco de 2×4 pontos em duas cores, a dos pontos e a do
fundo, escolhidas para dar o menor erro. A conversão é feita uma vez, antes: o
jogo só desenha o resultado.

## Converter

No computador, com um PNG:

```sh
mindstone image heroi.png              # cria heroi.ss
mindstone image foto.png --width 60    # com 60 caracteres de largura
```

Sem `--width`, cada pixel vira um ponto: um desenho de 32×32 ocupa 16×8
caracteres. As outras opções estão em
[Linha de comando](linha-de-comando.md#mindstone-image).

No celular, toque em ☰ e em **Importar arquivo**, no
[projeto](ide-android.md), e escolha a imagem. O app aceita também JPG, WebP e o
que mais o Android abrir, pergunta o nome e a largura e mostra uma prévia.

## Desenhar

O arquivo criado se usa como qualquer outro [módulo](arquivos.md):

```stonescript trecho
var heroi = import heroi
heroi.Draw(10, 5)
```

| No módulo | O que é |
|---|---|
| `Draw(x, y)` | desenha a imagem com o canto de cima à esquerda em `x`, `y` |
| `Draw(x, y, quadro)` | desenha um dos quadros |
| `w`, `h` | largura e altura em caracteres |
| `frames` | o número de quadros |

A imagem fica na mesma camada de `draw.Bg`: atrás dos componentes e dos prints
(veja [Ordem das camadas](desenho.md#ordem-das-camadas)). O que passa da borda
da tela é cortado.

## Animar

Dê várias imagens do mesmo tamanho, uma para cada quadro:

```sh
mindstone image andar1.png andar2.png andar3.png    # cria andar.ss
```

No celular, escolha todas de uma vez: a ordem é a dos números nos nomes.
`Draw` volta ao primeiro quadro depois do último, então basta um número que
cresce:

```stonescript rodar 40x6
var gosma = image.New(ascii
8 3 2
#5ac85a#141e28#287846#c8faaa
⠀⣠⣴⣶⣶⣦⣄⠀
.AAAAAA.
........
⣸⠛⢰⠀⡆⠀⠀⣇
ADB.B..A
.AAAAAA.
⢿⠀⠀⠒⠀⠀⣀⡿
A..B..AA
.AAAAAC.
⠀⠀⠀⠀⠀⠀⠀⠀
........
........
⣠⣶⢠⠀⡄⠀⣶⣤
ADB.B.AA
..AAAA..
=
asciiend)
draw.Bg(0, 0, #23304a, 40, 6)
gosma.Draw((time / 3) % 48 - 8, 2, time / 12)
```

As linhas iguais às do quadro anterior não são escritas de novo.

## Desenhos mais nítidos

- Cada bloco de 2×4 pontos tem só duas cores. Um desenho com até duas por bloco
  sai exatamente igual; com mais, as parecidas se juntam.
- São até 63 cores na imagem toda. `--colors` usa menos, e o arquivo fica menor.
- Os pontos transparentes deixam ver o que está atrás. Um bloco com algum ponto
  transparente tem uma cor só, a que mais combina com ele.
- Uma foto de 60×20 caracteres ocupa uns 7 KB de código, e uns 4 KB no jogo
  gerado para Android.

## O texto da imagem

O módulo guarda a imagem num texto e a cria com `image.New`, que também se usa
direto, como no exemplo acima.

| Função | Faz |
|---|---|
| `image.New(texto)` | cria uma imagem, com `Draw`, `w`, `h` e `frames` |

O texto começa pela largura, altura e número de quadros. A segunda linha tem as
cores: a primeira é `A`, depois `B`, e assim por diante até `Z`, `a` até `z`, `0`
até `9` e `*`. Depois, cada linha da imagem são três: os pontos, em caracteres
braille, a cor dos pontos e a do fundo. `.` é transparente, e `=` repete a linha
do quadro anterior.

O máximo é 500×500 caracteres por quadro. Um texto com erro para o script e
mostra a linha dele.

## Onde aparece

| Onde | Os pontos |
|---|---|
| Janela, navegador e Android | quadrados, sem espaço entre eles |
| Terminal | os da fonte do terminal, em geral redondos |

Os caracteres braille escritos num texto continuam redondos em todos.
