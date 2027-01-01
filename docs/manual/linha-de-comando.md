# Linha de comando

## Rodar

```sh
mindstone                 # abre o console
mindstone jogo.ss         # roda no terminal
mindstone --window jogo.ss
mindstone jogo.ss fase3   # com um argumento, em sys.args
mindstone --text soma.ss 1 2
```

| Opção | Faz |
|---|---|
| `--window` | abre numa janela |
| `--check` | só confere a sintaxe |
| `--width N`, `--height N` | tamanho inicial da tela |
| `--fps N` | frames por segundo iniciais |
| `--seed N` | fixa os números aleatórios |
| `-I PASTA` | outra pasta onde procurar arquivos importados |
| `--storage PASTA` | onde o storage é salvo |
| `--no-storage` | storage só em memória |
| `--text` | roda uma vez, [sem tela](ferramentas.md#programas-sem-tela) |
| `--files PASTA` | a [pasta](ferramentas.md#a-pasta-do-programa) em que o script lê e grava arquivos |
| `--` | o que vem depois é do script, mesmo que comece com `-` |
| `--version`, `--help` | versão e ajuda |

## Testar sem tela

| Opção | Faz |
|---|---|
| `--frames N` | roda N frames e imprime a tela final como texto |
| `--press F:AÇÃO` | aperta uma [ação](teclado.md#ações-key) no frame F |
| `--audio ARQ.wav` | com `--frames`, grava o [som](som.md) que o jogo tocaria |
| `--screenshot ARQ.bmp` | com `--window` e `--frames`, salva o último frame |
| `--ast`, `--tokens` | mostram como o script foi lido |

```sh
mindstone --seed 1 --frames 40 --press 10:down examples/snake.ss
```

Se houver erro de execução, o código de saída é 1. Serve para testes
automáticos.

## mindstone build

Gera um executável com o jogo dentro. Veja
[Gerar um executável](distribuir.md).

| Opção | Faz |
|---|---|
| `-o ARQUIVO` | onde salvar |
| `--name NOME` | nome do jogo e da pasta do storage |
| `--runtime ARQUIVO` | o `mindstone` de outro sistema |
| `--terminal` | o jogo abre no terminal, não numa janela |
| `--text` | um programa [sem tela](ferramentas.md#programas-sem-tela), que roda uma vez |
| `--app` | gera um `.app` de macOS |
| `-I PASTA` | outra pasta onde procurar arquivos importados |
| `--add CAMINHO` | leva mais um arquivo ou uma pasta para [`file.Read`](distribuir.md#arquivos-de-texto) |
| `--icon ARQUIVO` | Android: ícone, um PNG quadrado (432x432, por exemplo) |
| `--key ARQUIVO` | Android: chave de assinatura (PEM) |
| `--package NOME` | Android: identificador do app |
| `--version-code N` | Android: número da versão |
| `--version-name TEXTO` | Android: versão mostrada ao usuário |

## mindstone image

Transforma um PNG num script que o desenha. Veja [Imagens](imagens.md).

```sh
mindstone image heroi.png
mindstone image andar1.png andar2.png -o andar.ss --width 12
```

| Opção | Faz |
|---|---|
| `-o ARQUIVO` | onde salvar; sem ela, o nome da imagem com `.ss` |
| `--width N` | largura em caracteres, até 500; sem ela, um ponto para cada pixel |
| `--colors N` | número de cores, de 2 a 63 |

## mindstone pkg

Instala [pacotes](pacotes.md).

| Comando | Faz |
|---|---|
| `search [TERMO]` | procura no índice |
| `info NOME` | versões e dependências |
| `install [NOME[@VERSÃO]…]` | instala; sem nomes, o que está em `packages.cfg` |
| `update [NOME…]` | atualiza |
| `remove NOME…` | apaga |
| `list` | mostra os instalados |

`-g` usa a pasta global, e `--index URL` usa outro índice.

## Jogos prontos

Um executável gerado aceita `--frames`, `--press`, `--seed`, `--width`,
`--height`, `--fps`, `--storage`, `--no-storage`, `--window`, `--terminal`,
`--screenshot`, `--audio`, `--text` e `--files`. As outras palavras, e o que vem
depois de `--`, são os [argumentos](ferramentas.md#argumentos) do jogo.
