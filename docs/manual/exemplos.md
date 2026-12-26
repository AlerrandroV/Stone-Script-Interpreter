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
