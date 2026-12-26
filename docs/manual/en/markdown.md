# The markdown package

A Markdown reader written in StoneScript. It reads the text and builds the page
with [ui](interface.md) components. It is what shows this manual.

```sh
mindstone pkg install markdown
```

```stonescript trecho
config.fit = true
var md = import markdown
var area

func Open(text, target)
  web.Open(target)

?loc.begin
  md.AoClicar(Open)
  area = ui.AddScroll()
  area.w = screen.w
  area.h = screen.h
  md.Montar(area, md.Ler(file.Read("guide.md")), screen.w - 2)
```

## What it understands

- headings, paragraphs, `---` lines and `<!-- -->` comments;
- **bold**, *italics*, `code` and [links](markdown.md);
- lists with and without numbers, with levels;
- quotes and notes such as `> [!NOTE]`;
- tables;
- blocks of code, with colors for `stonescript`, `lua` and `sh`.

It does not understand HTML, images (they become links) or tables inside lists.

## Functions

The names are in Portuguese:

| Function | Does |
|---|---|
| `Ler(text)` | read: gives back the list of blocks |
| `Montar(panel, blocks, width)` | build: creates the components and gives back the height |
| `Titulos()` | `[anchor, y, level, text]` of each heading of the last page |
| `Posicao(anchor)` | the line of a heading, or `-1` |
| `Linha(text)` | a line of Markdown as text with `ui` marks |
| `Codigo(text, language)` | code with colors |
| `Ancora(heading)` | the anchor, the same as GitHub's |
| `SemMarcas(text)` | the text without the formatting |
| `Simples(text)` | lower case and without accents, for searches |

## Hooks

| Function | When it calls |
|---|---|
| `AoClicar(f)` | `f(text, target)`, when a link is clicked |
| `AoComentar(f)` | `f(panel, comment, y, width)`, for each `<!-- … -->` |
| `AoCodigo(f)` | `f(panel, block, y, width)`, after each block of code |

The last two give back the height they used. With them the manual replaces
`<!-- arte: capa 17 -->` with an animation and puts a stage under the examples
marked with `rodar`. On GitHub, the comments do not appear.

## Colors

Change them before building: `md.cor_link = #ff8800`. The others are
`cor_texto`, `cor_titulo`, `cor_subtitulo`, `cor_forte`, `cor_enfase`,
`cor_codigo`, `cor_apagada`, `cor_borda`, `fundo_codigo`, `cor_palavra`,
`cor_funcao`, `cor_string`, `cor_numero` and `cor_comentario`.

## Other languages

Anchors and searches work with Portuguese, Spanish and Russian letters. The
titles of the notes are in Portuguese; to change them, assign the four of them:

```stonescript trecho
var md = import markdown
md.avisos = ["TIP", "WARNING", "IMPORTANT", "NOTE"]
```
