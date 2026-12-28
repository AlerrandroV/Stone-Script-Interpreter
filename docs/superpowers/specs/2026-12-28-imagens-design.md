# Imagens em blocos braille

**Por quê:** quem faz um jogo desenha ou fotografa em outro programa e quer o
resultado na tela do MindStone, com cor e detalhe, sem pesar no jogo. O modelo
é de quem usa o projeto: cada caractere mostra 2×4 pontos e duas cores.

## O modelo

- A imagem é dividida em blocos de 2 pontos de largura por 4 de altura. Cada
  bloco é um caractere da tela.
- Cada bloco tem uma cor de fundo e uma cor dos pontos. Os 8 pontos são divididos
  em dois grupos do jeito que dá o **menor erro**, e a cor de cada grupo é a média
  dele. Numa foto, isso erra menos da metade do que as duas cores mais frequentes.
- Os 8 pontos seguem a ordem do braille: `11011000` é `⠛`, `01101100` é `⠶` e
  `00100111` é `⣤`.
- Uma tela de 120×40 caracteres mostra 240×160 pontos.
- **Transparência:** um ponto transparente deixa ver o que está atrás. Um bloco
  com algum ponto assim fica sem fundo, e os outros pontos dele têm uma cor só.

## Converter: uma vez, no desenvolvimento

No computador:

```
mindstone image heroi.png -o heroi.ss
mindstone image anda1.png anda2.png anda3.png -o anda.ss --width 20
```

- Vários arquivos, na ordem dada, viram os quadros de uma sequência. Todos têm o
  mesmo tamanho.
- Sem `--width`, cada pixel é um ponto: um desenho de 32×32 vira 16×8 caracteres.
  Com ele, a imagem é reduzida para tantos caracteres de largura, na proporção.
- `--colors N` limita a paleta, de 2 a 63. O padrão é 63.
- Lê PNG. No app do Android, também o que o próprio sistema abre, como JPG e WebP.

Na IDE do Android: no menu ☰, **Importar** uma ou mais imagens pergunta o nome e a
largura, mostra a prévia e cria o `.ss` no projeto.

## O código gerado

```
// heroi: 16x8 caracteres, 3 quadros. Feito por mindstone image.
var imagem = image.New(ascii
...
asciiend)
func Draw(x, y, quadro)
  imagem.Draw(x, y, quadro)
```

O texto tem a paleta e, para cada linha da imagem, os caracteres braille e as
cores deles, uma letra por cor. Assim o desenho aparece no próprio código. Numa
sequência, a linha igual à do quadro anterior não se repete.

Medido com duas fotos de 120×40 caracteres e 64 cores: 24 KB no projeto e 12 KB
dentro do APK.

## No jogo

```
var heroi = import heroi
heroi.Draw(10, 5)            // o primeiro quadro
heroi.Draw(10, 5, time / 6)  // a sequência, um quadro a cada 6
```

| Uso | Faz |
|---|---|
| `image.New(texto)` | uma imagem; texto errado é erro, com a linha |
| `imagem.Draw(x, y, [quadro])` | desenha na ordem dos outros desenhos; depois do último quadro, volta ao primeiro |
| `imagem.w`, `imagem.h`, `imagem.frames` | tamanho em caracteres e quantos quadros |

O jogo não lê PNG: leva só o código e o desenho dos blocos. Continua abaixo de
1 MB, ou 1,2 MB com Lua.

## Como aparece

| Onde | Pontos |
|---|---|
| Janela, navegador e Android | quadrados, sem frestas, pintados pelo motor |
| Terminal | os redondos da fonte do terminal |

O braille escrito como texto continua redondo em todos.

## Caminhos considerados

- **Converter em código** (escolhido por quem usa): o jogo só desenha, e o
  resultado pode ser lido e editado.
- **O jogo ler o PNG:** mais simples para quem programa, mas todo jogo carregaria
  o leitor e refaria a conversão a cada vez que abre.
- **Um arquivo binário próprio:** metade do tamanho no projeto e 10 KB no
  APK em vez de 12, mas não se vê nem se edita.
- **Uma fonte só para o braille,** a ideia original: no Android os jogos usam a
  fonte do aparelho. Pintar os quadrados dá o mesmo resultado em todos.

## Fora desta versão

Vídeo, GIF, espelhar e girar imagens, e escolher a fonte dos textos.

## Manual

Uma página nova, "Imagens", nos quatro idiomas, com uma animação do bloco 2×4
sendo formado, além da linha de comando, da IDE, do `docs/SPEC.md` e do sumário.
