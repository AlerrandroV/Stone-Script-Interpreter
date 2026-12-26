# Установка и публикация

<!-- arte: pacotes 6 -->

`mindstone pkg` устанавливает библиотеки для StoneScript и Lua.

```sh
mindstone pkg search            # список пакетов
mindstone pkg install caixa     # ставит caixa и то, что ей нужно
mindstone pkg list
```

```stonescript trecho
var caixa = import caixa
>`2,1,@caixa.Topo(20)@
>`2,2,@caixa.Meio("Очки: 10", 20)@
>`2,3,@caixa.Base(20)@
```

Пакеты лежат в `packages/` в текущей папке. Файл `packages.cfg` хранит, что
использует проект: тот, кто скачает проект, выполнит `mindstone pkg install` и
получит те же пакеты. С `-g` пакет доступен всем проектам.

## Пакеты в каталоге

| Пакет | Для чего |
|---|---|
| `texto` | повторять, дополнять и ставить текст по центру |
| `caixa` | текстовые рамки |
| `json` | переводить значения в JSON (Lua) |
| [`markdown`](markdown.md) | показывать Markdown с помощью `ui` |

Названия их функций — на португальском.

## Публикация

1. Создайте `registry/name/1.0.0/` с файлом `main.ss` (или `init.lua` для Lua).
2. Добавьте раздел в `registry/index.txt`:

```texto
[name 1.0.0]
description = Что делает пакет, одной строкой
license = MIT
author = ваше имя
depends = texto
file = main.ss name/1.0.0/main.ss SHA256_ФАЙЛА
```

3. Откройте pull request. CI установит все пакеты и проверит хеши.

SHA-256 даёт команда `sha256sum main.ss`. **Опубликованная версия не меняется**:
чтобы что-то исправить, создайте новую версию.

Пакет может лежать и в вашем репозитории, тогда каталог указывает на ZIP. Полный
формат описан в
[registry/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/registry/README.md).

## Безопасность

Каталог и загрузки идут по `https`, и каждый файл перед установкой сверяется со
своим SHA-256. Это гарантирует, что файл — тот самый, из каталога, но не то, что код
хорош: читайте то, что устанавливаете.
