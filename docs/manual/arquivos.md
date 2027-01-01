# Vários arquivos

Um jogo pode ser dividido em arquivos. Cada um tem as próprias variáveis e
funções.

## import

`import` carrega um arquivo e devolve sempre **o mesmo objeto**. O arquivo roda
a cada frame, como parte do script que o importou:

```stonescript trecho
var util = import util        // util.ss, na mesma pasta
var inimigos = import jogo/inimigos

>`1,1,@util.Moldura("oi")@
inimigos.velocidade = 2
```

As funções e variáveis de fora do arquivo viram membros: `util.Moldura`,
`inimigos.velocidade`.

## new

`new` cria um **objeto novo** a cada vez. O arquivo roda uma vez só, na
criação:

```stonescript trecho
// bola.ss
var x = 0
var y = 0
func Mover(dx)
  x = x + dx
func ToString()
  return "bola em " + x + "," + y
```

```stonescript trecho
// main.ss
var a = new bola
var b = new bola
a.Mover(1)
b.Mover(2)
>`1,1,@a@
>`1,2,@b@
```

`ToString()` diz como o objeto aparece quando vira texto.

| | `import` | `new` |
|---|---|---|
| Objetos | um só | um novo por vez |
| O corpo roda | a cada frame | uma vez |
| Bom para | bibliotecas, telas | inimigos, tiros |

## Onde os arquivos são procurados

Nesta ordem:

1. a pasta do script que importa;
2. a pasta do script principal;
3. as subpastas `Stonescript` e `packages` dela;
4. as pastas passadas com `-I`;
5. a pasta global de [pacotes](pacotes.md).

Em cada uma, `import nome` tenta `nome.ss`, `nome.txt`, `nome.stone` e
`nome/main.ss`. Importar em círculo é erro.

## Ler arquivos de texto

`file.Read` devolve o conteúdo de um arquivo de texto das mesmas pastas, ou
`null` se ele não existir. `file.Exists` só diz se ele existe:

```stonescript trecho
var NL = ascii


asciiend
var fase = string.Split(file.Read("fases/1.txt"), NL)
```

O caminho usa `/`, é relativo e não pode ter `..`. Para gravar,
veja [Ferramentas e arquivos](ferramentas.md#ler-e-gravar). Ao gerar o jogo, os arquivos com o caminho inteiro
escrito vão junto sozinhos; para os outros, veja
[Arquivos de texto](distribuir.md#arquivos-de-texto).
