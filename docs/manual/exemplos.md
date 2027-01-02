# Jogos de exemplo

Os jogos abaixo vêm na pasta `examples/` do projeto. Aqui eles rodam dentro da
página: clique no jogo para jogar, e aperte Esc para devolver o teclado à
página.

## Cobrinha

Setas, WASD ou toque viram, Enter recomeça. O recorde fica salvo com
[storage](dados.md).

<!-- jogo: snake 40x20 -->

[Código da cobrinha](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/snake.ss)

## Cripta

Um tiro em primeira pessoa com três fases, monstros e texturas, escrito todo
em StoneScript. Precisa de 120 colunas, então rode no seu computador ou no app
Android:

```sh
mindstone --window examples/cripta.ss
```

| Ação | Teclado | Controle |
|---|---|---|
| Andar | WASD ou ↑ ↓ | analógico esquerdo |
| Virar | ← → | analógico direito |
| Atirar | Espaço | R2 |
| Correr | Shift | L1 |
| Mapa | Tab | Select/Share |
| Pausa | P | Start/Options |
| Som | M | |

Na tela de toque, arraste no lado esquerdo para andar e no direito para mirar.
Segure ATIRAR para atirar sem parar e arraste sem soltar para corrigir a mira:
ela gira pela metade, com mais precisão. Os botões aparecem no primeiro toque.

[Código da Cripta](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/cripta.ss)

## Freedoom

A primeira fase do [Freedoom](https://freedoom.github.io) para andar por dentro: o
mapa de verdade, com alturas, escadas, portas, elevadores, texturas e luz. Cada
letra é um quadrado de cor cheia, como na Cripta, e os monstros, itens e armas são
desenhados em letras, em `figuras.ss`. Por cima das paredes, do chão e do teto vão
sinais ao acaso, num tom diferente do fundo: braille, letras ou nada. O motor é todo em StoneScript.
Ache a chave azul e a saída, com quatro tipos de monstro, quatro armas, itens e
barris que explodem. Pede 120 colunas e 36 linhas:

```sh
mindstone --window examples/freedoom/main.ss
```

| Ação | Teclado | Toque | Controle |
|---|---|---|---|
| Andar | WASD ou ↑ ↓ | arraste à esquerda | analógico esquerdo |
| Girar | ← → ou Q, E | arraste à direita | analógico direito |
| Abrir, chamar o elevador | Espaço | ABRIR | A |
| Correr | Shift | | L1 |
| Atirar | F ou Ctrl | segure ATIRAR e arraste para mirar | R2 |
| Trocar de arma | 1 a 4, ou Tab | ARMA | Y |
| Mudar o fundo | V | FUNDO | X |

O mapa e a cor das paredes vêm do arquivo do Freedoom, pelo conversor
`tools/freedoom.py`, e seguem a licença dele, que está na pasta do jogo.

[Código do Freedoom](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/freedoom/main.ss)

## Blocos

Encaixe as peças que caem e complete linhas. Tudo na tela é desenhado com
pontos [braille](imagens.md): cada bloco tem 8x8 pontos, a peça desliza ponto a
ponto e a linha completa vira poeira. Pede 84 colunas e 42 linhas no computador;
no celular, joga-se em pé.

```sh
mindstone --window examples/blocos.ss
```

| Ação | Teclado | Toque | Controle |
|---|---|---|---|
| Mover | ← → | arraste para os lados | direcional |
| Descer | ↓ | arraste para baixo | ↓ |
| Girar | ↑, Z ao contrário | um toque | A, B ao contrário |
| Derrubar | Espaço | jogue o dedo para baixo | ↑ |
| Guardar a peça | C | toque em GUARDA | L1 |
| Pausa | P | toque em PONTOS | Start/Options |
| Música | M | na pausa, embaixo | Select/Share |

O contorno pontilhado mostra onde a peça vai cair. A cada dez linhas o nível
sobe e as peças caem mais depressa. As imagens são montadas pelo próprio script,
com [`image.New`](imagens.md#o-texto-da-imagem).

[Código dos blocos](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/blocos.ss)

## Ilha

Um mapa sem fim feito com [ruído](matematica.md#ruído-terrenos-e-nuvens). Setas,
WASD ou arrastar movem o mapa, e Enter vai para outro mundo.

<!-- jogo: ilha 64x24 -->

[Código da ilha](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/ilha.ss)

## Sons

Uma mesa de efeitos e uma música nos seis [timbres](som.md#timbres). Dentro da
página ela seria muda, então rode-a no computador ou no app:

```sh
mindstone examples/sons.ss
```

[Código dos sons](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/sons.ss)

## Piano

Um teclado de duas oitavas para criar as músicas dos seus jogos. No celular,
toque com vários dedos ou deslize por cima das teclas.

```sh
mindstone --window examples/piano.ss
```

1. **GRAVAR** começa a gravação, que conta a partir da primeira nota. De novo,
   termina. O máximo é um minuto.
2. Uma janela pergunta o nome da música. **OUVIR** toca o que foi gravado,
   **DESCARTAR** joga fora e **SALVAR** guarda num arquivo WAV.
3. **MÚSICAS** abre todas as que você salvou, para ouvir, renomear, copiar o
   código, exportar ou apagar.

### Levar a música para o seu jogo

| | WAV | Código |
|---|---|---|
| O que é | o som exato do que você tocou | um `audio.Notes([…])` |
| Como sai | **EXPORTAR** abre a tela de salvar do sistema; no navegador, baixa o arquivo | **CÓDIGO** copia; cole no seu script |
| No jogo | ponha o arquivo no projeto e use `audio.Load("tema.wav")` | nada mais |
| Tamanho | uns 5 MB por minuto | poucas linhas |

No app do Android, abra o projeto do jogo e traga o arquivo com **Importar**, no
menu ☰. O código fica assim:

```stonescript
// Feita no Piano do mindstone
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

### Teclas

| Ação | Teclado |
|---|---|
| Oitava de baixo | Z S X D C V G B H N J M |
| Oitava de cima | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Gravar, ouvir | Espaço, Enter |
| Músicas, copiar o código | L, P |
| Mudar a oitava | ← → |
| Mudar o timbre, o ritmo | ↑, ↓ |

O **ritmo** é a precisão do código: com 0.05 s ele segue melhor o que você
tocou, e com 0.25 s fica mais curto. Pode ser trocado depois de gravar, e não
muda o WAV. O código guarda uma melodia só: quando uma nota começa, as
anteriores param, a não ser que comecem juntas, como um acorde.

[Código do piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

## Novidades

Mostra as últimas versões do MindStone, buscadas no GitHub com [http](rede.md) e
lidas com [JSON](json.md). Toque ou aperte Enter para atualizar. Precisa de
internet, então rode no seu computador, no app Android ou numa página gerada:

```sh
mindstone --window examples/noticias.ss
```

[Código das novidades](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/noticias.ss)

## Olá

O menor exemplo: texto, cores e uma tecla.

<!-- jogo: hello 50x12 -->

## O próprio manual

O site deste manual também é um exemplo: menu, busca, páginas e animações são
scripts da pasta
[site/](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/site).
Para rodá-lo no terminal, a partir do código do projeto:

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone -I ../docs -I ../examples main.ss
```
