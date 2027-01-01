# Сохранение данных

<!-- arte: dados 7 -->

`storage` хранит значения от одной игры до другой:

```stonescript rodar 40x4
var visits = 0
?loc.begin
  visits = storage.Incr("visits")
>`1,1,Этот пример открывали: @visits@
```

(В примерах этого руководства storage живёт, только пока открыта страница.)

| Функция | Что делает |
|---|---|
| `storage.Set(key, value)` | сохраняет |
| `storage.Get(key)` | читает или возвращает `null` |
| `storage.Get(key, default)` | читает или возвращает значение по умолчанию |
| `storage.Has(key)` | говорит, есть ли такой ключ |
| `storage.Incr(key)` | прибавляет 1 к целому, сохраняет и возвращает его |
| `storage.Incr(key, n)` | прибавляет `n` |
| `storage.Delete(key)` | удаляет |
| `storage.Keys()` | перечисляет ключи |

Хранятся только числа, строки, логические значения и `null`. У каждого скрипта своё
место: импортированный файл не видит чужих ключей.

О длинных текстах и файлах читайте в разделе
[Инструменты и файлы](ferramentas.md).

## Хранение списков и объектов

Соберите их в текст с помощью [JSON](json.md):

```stonescript trecho
storage.Set("map", json.Text([1, 2, 3]))
var map = json.Parse(storage.Get("map", "[]"))
```

## Где это лежит

| Где работает | Папка |
|---|---|
| Linux и macOS | `~/.local/share/mindstone/` |
| Windows | `%LOCALAPPDATA%\mindstone\` |
| Игра, собранная через `build` | `games/НАЗВАНИЕ/` внутри папки выше |
| Android | закрытая область приложения, отдельная для каждого проекта |
| Браузер | IndexedDB сайта |

`--storage ПАПКА` выбирает другую папку, а `--no-storage` хранит всё только в
памяти.
