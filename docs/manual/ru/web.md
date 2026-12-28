# Браузер

<!-- arte: web 7 -->

Интерпретатор собирается и в WebAssembly. С ним сборка делает **одну
HTML-страницу** с игрой внутри:

```sh
mindstone build game.ss --name "Моя игра" --runtime mindstone-web.html
```

`game.html` открывается двойным щелчком, без сервера, и её можно разместить на
GitHub Pages, на itch.io (вид «HTML») или на любом сайте.

[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) есть на странице [Установка](instalacao.md#скачать). Если открыть
его без игры, он предложит выбрать скрипты `.ss` на диске и запустит их.

## Отличия

| Тема | В браузере |
|---|---|
| Экран | `<canvas>` с тем же шрифтом, что и в окне |
| Esc | доходит до скрипта и не закрывает игру |
| [storage](dados.md) | лежит в IndexedDB; пропадёт, если пользователь очистит данные сайта |
| [звук](som.md) | начинается после первого щелчка, касания или клавиши |
| `loc.Leave()` | показывает «Fim de jogo» (конец игры) и кнопку, чтобы начать заново |
| [сеть](rede.md) | только с сайтами, которые разрешают доступ с других страниц |
| `sys.os` | `"Web"` |
| клавиатура телефона | открывается при касании [текстового поля](interface.md#списки-вкладки-и-поля) |

## Целый сайт на StoneScript

Это руководство — такой сайт. Из чего он состоит:

- [`config.fit`](configuracao.md#на-весь-экран) подгоняет сетку под страницу;
- [`web.path`](configuracao.md#web) даёт каждому экрану адрес и заставляет работать
  кнопку «Назад»;
- [`web.language`](configuracao.md#web) подсказывает, на каком языке открыться;
- [`web.Open` и `web.Copy`](configuracao.md#web) открывают ссылки и копируют текст;
- [`ui`](interface.md) делает меню, поиск и прокрутку;
- пакет [`markdown`](markdown.md) показывает тексты.

> [!NOTE]
> Программы чтения с экрана и поисковые системы не читают то, что нарисовано на
> canvas. Поэтому руководство есть и в виде
> [Markdown на GitHub](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## iPhone и iPad

Разместите страницу на `https`, откройте её в Safari и выберите «Поделиться» → **На
экран «Домой»**. У игры появится значок, и она будет открываться на весь экран.

## Сборка веб-версии

Если установлен [Emscripten](https://emscripten.org):

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Получится `build-web/mindstone-web.html`.
