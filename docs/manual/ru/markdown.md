# Пакет markdown

Чтение Markdown, написанное на StoneScript. Пакет читает текст и собирает страницу
из компонентов [ui](interface.md). Именно он показывает это руководство.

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

## Что он понимает

- заголовки, абзацы, линии `---` и комментарии `<!-- -->`;
- **жирный**, *курсив*, `код` и [ссылки](markdown.md);
- списки с номерами и без, с уровнями;
- цитаты и примечания вроде `> [!NOTE]`;
- таблицы;
- блоки кода с раскраской для `stonescript`, `lua` и `sh`.

Он не понимает HTML, картинки (они становятся ссылками) и таблицы внутри списков.

## Функции

Названия — на португальском:

| Функция | Что делает |
|---|---|
| `Ler(text)` | читает: возвращает список блоков |
| `Montar(panel, blocks, width)` | собирает: создаёт компоненты и возвращает высоту |
| `Titulos()` | `[якорь, y, уровень, текст]` каждого заголовка последней страницы |
| `Posicao(anchor)` | строка заголовка или `-1` |
| `Linha(text)` | строка Markdown как текст с метками `ui` |
| `Codigo(text, language)` | раскрашенный код |
| `Ancora(heading)` | якорь, такой же, как на GitHub |
| `SemMarcas(text)` | текст без оформления |
| `Simples(text)` | строчными буквами и без знаков над ними, для поиска |

## Обработчики

| Функция | Когда вызывает |
|---|---|
| `AoClicar(f)` | `f(text, target)` при щелчке по ссылке |
| `AoComentar(f)` | `f(panel, comment, y, width)` для каждого `<!-- … -->` |
| `AoCodigo(f)` | `f(panel, block, y, width)` после каждого блока кода |

Два последних возвращают высоту, которую заняли. С их помощью руководство заменяет
`<!-- arte: capa 17 -->` анимацией и ставит сцену под примерами с пометкой `rodar`.
На GitHub комментарии не видны.

## Цвета

Меняйте их до сборки: `md.cor_link = #ff8800`. Остальные: `cor_texto`,
`cor_titulo`, `cor_subtitulo`, `cor_forte`, `cor_enfase`, `cor_codigo`,
`cor_apagada`, `cor_borda`, `fundo_codigo`, `cor_palavra`, `cor_funcao`,
`cor_string`, `cor_numero` и `cor_comentario`.

## Другие языки

Якоря и поиск работают с португальскими, испанскими и русскими буквами. Заголовки
примечаний — на португальском; чтобы сменить их, присвойте все четыре:

```stonescript trecho
var md = import markdown
md.avisos = ["TIP", "WARNING", "IMPORTANT", "NOTE"]
```
