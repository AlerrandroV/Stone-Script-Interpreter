# Архитектура

<!-- arte: arquitetura 7 -->

Проект — это библиотека на C++17, `stone_core`, и небольшая программа для каждого
места, где она работает.

## От текста к экрану

| Этап | Файл | Что делает |
|---|---|---|
| Логические строки | `src/source.cpp` | склеивает `^`, убирает комментарии, выделяет блоки `ascii` |
| Лексер | `src/lexer.cpp` | разбивает каждую строку на токены |
| Парсер | `src/parser.cpp` | строит дерево (`include/stone/ast.hpp`) |
| Интерпретатор | `src/interpreter.cpp` | обходит дерево в каждом кадре |
| Среда выполнения | `src/runtime.cpp` | экран, ввод и `config`; выполняет кадры |

Байт-кода нет: дерево выполняется напрямую.

## Встроенные библиотеки

| Файл | Содержимое |
|---|---|
| `src/natives.cpp` | `math`, `string`, `color`, `storage` |
| `src/runtime.cpp` | `draw`, `config`, `mouse`, `keyboard`, `touch`, `web`… |
| `src/ui.cpp` | `ui` |
| `src/advanced_math.cpp` | расширенная [математика](matematica.md) |
| `src/audio_library.cpp` | объект `audio` вместе с `src/synth.cpp` (волны и тембры) и `src/audio.cpp` (WAV и микшер) |
| `src/image.cpp` | объект `image`. [Изображения](imagens.md) преобразует `src/image_convert.cpp`, который в игры не попадает |
| `src/file_library.cpp` | объект [`file`](ferramentas.md): папка программы, из которой скрипт не выходит |
| `src/http_library.cpp` | объект [`http`](rede.md) и очередь запросов (`src/http.cpp`). С сетью говорит сама система: `src/http_curl.cpp` на компьютерах, `web/shell.html` в браузере и `GameNetwork.kt` на Android |
| `src/json_library.cpp` | объекты [JSON](json.md) |
| `src/lua_bridge.cpp` | мост к Lua |

Встроенный объект — это `HostObject`: одна таблица свойств и одна таблица функций.
Проверка руководства читает эти таблицы, чтобы знать, что должно быть описано.

## Где это работает

| Программа | Файлы |
|---|---|
| Терминал | `src/terminal_runner.cpp`, `src/terminal_posix.cpp`, `src/terminal_windows.cpp` |
| Окно | `src/window_runner.cpp` (SDL3) |
| Браузер | `src/web_runner.cpp` и `web/shell.html` |
| Android, экран игры | `android/player/` (Kotlin, ядро через JNI) |
| Android, собранные игры | `android/game/`: только экран игры |
| Android, среда разработки | `android/app/`: проекты, редактор, версии, GitHub и терминал |
| Android, экран терминала | `android/terminal/`: собирает библиотеки терминала Termux |

Каждая передаёт ввод в `Runtime`, просит кадр и показывает полученную сетку. Окно и
браузер рисуют одним и тем же растровым шрифтом, частью GNU Unifont.

`Mixer` складывает звуки, а программа отправляет результат на выход: SDL3 на
компьютере, `AudioTrack` на Android и Web Audio в браузере.

## Устройство ui

`Ui` — это дерево узлов. В каждом кадре:

1. ввод попадает к компоненту под указателем, и вызываются функции, которые дал
   скрипт;
2. видимые сцены продвигаются на кадр;
3. скрипт выполняется и может менять компоненты;
4. дерево рисуется поверх `draw` и под выводом.

Сцена — это полный `Runtime` внутри другого, со своим storage в памяти.

## Упаковка

`src/bundle.cpp` собирает скрипты в пакет и добавляет его к среде выполнения.
`src/apk.cpp` собирает и подписывает APK, а `src/packages.cpp` отвечает за
`mindstone pkg`.

## Решения

[Спецификация](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md)
(на португальском) по каждому правилу говорит, что взято из руководства игры, а что
решено в этом проекте. В спорных вопросах о языке опирайтесь на неё.
