# Pacote markdown

Um leitor de Markdown escrito em StoneScript. Ele lê o texto e monta a página
com componentes da [ui](interface.md). É ele que mostra este manual.

```sh
mindstone pkg install markdown
```

```stonescript trecho
config.fit = true
var md = import markdown
var area

func Abrir(texto, destino)
  web.Open(destino)

?loc.begin
  md.AoClicar(Abrir)
  area = ui.AddScroll()
  area.w = screen.w
  area.h = screen.h
  md.Montar(area, md.Ler(file.Read("guia.md")), screen.w - 2)
```

## O que ele entende

- títulos, parágrafos, linhas `---` e comentários `<!-- -->`;
- **negrito**, *itálico*, `código` e [links](markdown.md);
- listas com e sem número, com níveis;
- citações e avisos como `> [!NOTE]`;
- tabelas;
- blocos de código, com cores para `stonescript`, `lua` e `sh`.

Não entende HTML, imagens (viram links) nem tabelas dentro de listas.

## Funções

| Função | Faz |
|---|---|
| `Ler(texto)` | devolve a lista de blocos |
| `Montar(painel, blocos, largura)` | cria os componentes e devolve a altura |
| `Titulos()` | `[âncora, y, nível, texto]` de cada título da última página |
| `Posicao(âncora)` | a linha de um título, ou `-1` |
| `Linha(texto)` | uma linha de Markdown como texto com marcas da `ui` |
| `Codigo(texto, linguagem)` | código com cores |
| `Ancora(título)` | a âncora, igual à do GitHub |
| `SemMarcas(texto)` | o texto sem a formatação |
| `Simples(texto)` | minúsculas e sem acento, para buscas |

## Ganchos

| Função | Quando chama |
|---|---|
| `AoClicar(f)` | `f(texto, destino)`, ao clicar num link |
| `AoComentar(f)` | `f(painel, comentário, y, largura)`, para cada `<!-- … -->` |
| `AoCodigo(f)` | `f(painel, bloco, y, largura)`, depois de cada bloco de código |

Os dois últimos devolvem a altura que usaram. Com eles o manual troca
`<!-- arte: capa 17 -->` por uma animação e põe um palco embaixo dos exemplos
marcados com `rodar`. No GitHub, os comentários não aparecem.

## Cores

Mude antes de montar: `md.cor_link = #ff8800`. As outras são `cor_texto`,
`cor_titulo`, `cor_subtitulo`, `cor_forte`, `cor_enfase`, `cor_codigo`,
`cor_apagada`, `cor_borda`, `fundo_codigo`, `cor_palavra`, `cor_funcao`,
`cor_string`, `cor_numero` e `cor_comentario`.

## Outros idiomas

As âncoras e as buscas funcionam com as letras do português, do espanhol e do
russo. Os títulos dos avisos vêm em português; para mudá-los, atribua os quatro:

```stonescript trecho
var md = import markdown
md.avisos = ["TIP", "WARNING", "IMPORTANT", "NOTE"]
```
