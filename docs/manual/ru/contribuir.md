# Участие в проекте

<!-- arte: contribuir 7 -->

Сообщения об ошибках, правки руководства, пакеты и код приветствуются на
[github.com/AlerrandroV/Stone-Script-Interpreter](https://github.com/AlerrandroV/Stone-Script-Interpreter).

## Подготовка

В Linux сначала установите заголовки для окна:

```sh
sudo apt install cmake g++ libreadline-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
  wayland-protocols libegl1-mesa-dev libgles2-mesa-dev libdrm-dev \
  libgbm-dev libudev-dev libdbus-1-dev libdecor-0-dev
```

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Без окна, с `-DMINDSTONE_WINDOW=OFF`, заголовки не нужны.

## Проверки

Каждый `tests/test_*.cpp` — простая программа с `CHECK` и `CHECK_EQ`. CI запускает их
все в Linux, macOS и Windows, с санитайзерами и на других архитектурах.

К исправленной ошибке прилагается проверка, которая до исправления не проходила.

Прежде чем отправить изменение, запустите `tools/check.sh`: он соберёт проект,
выполнит проверки, поищет дефекты в C++ с помощью `clang-tidy` 18 и, если есть
Android SDK, проверит приложение. Для одной части: `tools/check.sh core`, `tidy`
или `android`.

## Руководство меняется вместе с кодом

Страницы лежат в `docs/manual/`. Любое изменение кода, которое заметит пользователь,
обновляет руководство **в том же коммите**. Проверка `docs` помогает и не проходит,
если:

- встроенной функции, компонента или параметра нет в руководстве;
- ссылка или якорь не существует;
- пример не компилируется или пример с `rodar` выдаёт ошибку;
- страницы нет в оглавлении (`docs/manual/README.md`);
- в переводе не те же страницы или на странице не те же заголовки, примеры, таблицы
  и ссылки.

Проверки `site_*` открывают все страницы сайта на всех языках, на широком экране и на
экране телефона, и запускают анимацию.

### Как написать страницу

Это обычный Markdown, который читается и на GitHub. Сайт понимает ещё три вещи:

| В файле | На сайте |
|---|---|
| ` ```stonescript rodar 40x8 ` | пример работает сразу под кодом, 40 столбцов на 8 строк |
| `<!-- arte: name 7 -->` | анимация `site/arte/name.ss` высотой 7 строк |
| `<!-- jogo: snake 40x20 -->` | игра `examples/snake.ss` |

Код, который не работает сам по себе, потому что импортирует файл, которого нет у
читателя, помечается ` ```stonescript trecho `. Его синтаксис всё равно проверяется.

### Переводы

Руководство пишется на португальском, в `docs/manual/`, и переводится в папках `en`,
`es` и `ru` с теми же именами файлов. Изменение на одной странице делается на всех
четырёх. Тексты самого сайта и слова внутри анимации лежат в `site/textos.ss`.

Код примеров тоже переводится, кроме того, что пишется как есть: `rodar`, `trecho`,
имена функций и файлов.

### Как посмотреть сайт

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone --window -I ../docs -I ../examples main.ss
```

Сайт публикуется сам при каждом push в `main`.

## Выпуск версии

Измените номер в `project(mindstone VERSION …)` в файле `CMakeLists.txt` и в двух
файлах, которые там названы. Когда изменение попадает в `main` и все проверки
проходят, workflow `release.yml` сам создаёт тег и
[Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases) с
программами, подписанным APK и веб-страницей.

Чтобы сначала проверить, ничего не публикуя:

```sh
GH_REPO=AlerrandroV/Stone-Script-Interpreter tools/release.sh COMMIT --dry-run
```
