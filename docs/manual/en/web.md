# Browser

<!-- arte: web 7 -->

The interpreter is also compiled to WebAssembly. With it, the build makes a
**single HTML page** with the game inside:

```sh
mindstone build game.ss --name "My Game" --runtime mindstone-web.html
```

`game.html` opens with a double click, without a server, and can be hosted on
GitHub Pages, on itch.io ("HTML" kind) or on any site.

[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) is in [Installation](instalacao.md#download). Opened
without a game, it asks for `.ss` scripts from your disk and runs them.

## Differences

| Subject | In the browser |
|---|---|
| Screen | a `<canvas>` with the same font as the window |
| Esc | reaches the script, does not close the game |
| [storage](dados.md) | kept in IndexedDB; it is gone if the user clears the site's data |
| [sound](som.md) | starts after the first click, touch or key |
| `loc.Leave()` | shows "Fim de jogo" (game over) and a button to start again |
| [network](rede.md) | only with sites that allow access from other pages |
| `sys.os` | `"Web"` |
| phone keyboard | opens when a [text field](interface.md#lists-tabs-and-fields) is touched |

## A whole site in StoneScript

This manual is one. The pieces:

- [`config.fit`](configuracao.md#filling-the-screen) fits the grid to the page;
- [`web.path`](configuracao.md#web) gives each screen an address and makes the
  Back button work;
- [`web.language`](configuracao.md#web) tells which language to open it in;
- [`web.Open` and `web.Copy`](configuracao.md#web) open links and copy text;
- [`ui`](interface.md) makes menus, search and scrolling;
- the [`markdown`](markdown.md) package shows the texts.

> [!NOTE]
> Screen readers and search engines do not read what is in a canvas. That is why
> this manual also exists as
> [Markdown on GitHub](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## iPhone and iPad

Host the page on `https`, open it in Safari and use Share → **Add to Home
Screen**. The game gets an icon and opens in full screen.

## Building the runtime

With [Emscripten](https://emscripten.org) installed:

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Out comes `build-web/mindstone-web.html`.
