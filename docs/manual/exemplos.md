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
2. **OUVIR** toca o que foi gravado.
3. **COPIAR** põe na área de transferência o código da música. Cole no seu
   script:

```stonescript
// Feita no Piano do mindstone
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

| Ação | Teclado |
|---|---|
| Oitava de baixo | Z S X D C V G B H N J M |
| Oitava de cima | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Gravar, ouvir | Espaço, Enter |
| Copiar, limpar | P, L |
| Mudar a oitava | ← → |
| Mudar o timbre, o ritmo | ↑, ↓ |

O **ritmo** é a precisão da gravação: com 0.05 s ela segue melhor o que você
tocou, e com 0.25 s sai um código mais curto. Ele e o timbre podem ser trocados
depois de gravar. O código guarda uma melodia só: quando uma nota começa, as
anteriores param, a não ser que comecem juntas, como um acorde.

[Código do piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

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
