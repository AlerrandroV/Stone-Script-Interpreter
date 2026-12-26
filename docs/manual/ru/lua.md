# Lua

<!-- arte: lua 7 -->

В `mindstone` встроена Lua 5.4, на всех системах. Используйте её для того, что
StoneScript делает не очень хорошо: большие таблицы, тяжёлые вычисления,
библиотеки.

```stonescript rodar 40x5
var score = 0
lua.Run("stone.score = stone.score + 1")
>`1,1,Очки: @score@
>`1,2,2^10 = @lua.Eval("2^10")@
```

## Из StoneScript в Lua

| Функция | Что делает |
|---|---|
| `lua.Run(code)` | выполняет код и возвращает значение его `return` |
| `lua.Eval(expression)` | возвращает значение выражения |
| `lua.Import(name)` | загружает модуль, как `require` |
| `lua.Call(name, args…)` | вызывает глобальную функцию Lua |
| `lua.Get(name)`, `lua.Set(name, value)` | читает и меняет глобальную переменную Lua |
| `lua.Console(code)` | выражение или код, как `.lua` в консоли |
| `lua.version` | версия, `"Lua 5.4.7"` |

На всю игру одно состояние Lua, и оно живёт, пока работает игра.

## Модули

```lua
-- util.lua в папке игры
local M = {}
function M.sum(a, b) return a + b end
function M.best() return stone.storage.Get("best", 0) end
return M
```

```stonescript trecho
var util = lua.Import("util")
>`1,1,@util.sum(2, 3)@
```

Модули ищутся в [тех же папках, что и import](arquivos.md#где-ищутся-файлы), как
`name.lua`, `name/init.lua` или `name/main.lua`.

## Из Lua в StoneScript

Глобальная `stone` — это скрипт, который вызвал Lua:

| В Lua | Что делает |
|---|---|
| `stone.x`, `stone.x = 1` | читает и меняет переменную `x` скрипта |
| `stone.F(1)` | вызывает функцию `F` |
| `stone.math`, `stone.storage`… | встроенные объекты |
| `stone.print(…)` или `print(…)` | рисует, как `>` |
| `stone.eval(e)`, `stone.run(c)` | выполняют StoneScript |

## Как преобразуются значения

| Lua | StoneScript |
|---|---|
| `nil` | `null` |
| число, строка, логическое | то же самое |
| список `1..n` | array (**копия**) |
| другая таблица | объект: `t.field`, `t.field = x`, `t.F(a)` |
| функция | значение, которое можно вызвать: `f(1)` |

Первая позиция в Lua — 1, а в StoneScript — 0.

## Пределы

- Каждый вызов может длиться до 5 секунд; потом это ошибка.
- `os.exit` нет. Остальные стандартные библиотеки доступны.

> [!WARNING]
> Во встроенной Lua есть `io` и `os`: она может читать и удалять файлы. Запускайте
> чужие скрипты с той же осторожностью, что и любую программу.
