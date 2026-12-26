# Lua

<!-- arte: lua 7 -->

`mindstone` has Lua 5.4 built in, on every system. Use it for what StoneScript
does not do well: large tables, heavy math, libraries.

```stonescript rodar 40x5
var score = 0
lua.Run("stone.score = stone.score + 1")
>`1,1,Score: @score@
>`1,2,2^10 = @lua.Eval("2^10")@
```

## From StoneScript to Lua

| Function | Does |
|---|---|
| `lua.Run(code)` | runs a piece of code and gives back the value of its `return` |
| `lua.Eval(expression)` | gives back the value of the expression |
| `lua.Import(name)` | loads a module, like `require` |
| `lua.Call(name, args…)` | calls a global Lua function |
| `lua.Get(name)`, `lua.Set(name, value)` | reads and changes a Lua global |
| `lua.Console(code)` | expression or code, like `.lua` in the console |
| `lua.version` | the version, `"Lua 5.4.7"` |

There is a single Lua state per game, and it lasts while the game runs.

## Modules

```lua
-- util.lua, in the game's folder
local M = {}
function M.sum(a, b) return a + b end
function M.best() return stone.storage.Get("best", 0) end
return M
```

```stonescript trecho
var util = lua.Import("util")
>`1,1,@util.sum(2, 3)@
```

Modules are looked for in the
[same folders as import](arquivos.md#where-files-are-looked-for), as `name.lua`,
`name/init.lua` or `name/main.lua`.

## From Lua to StoneScript

The global `stone` is the script that called Lua:

| In Lua | Does |
|---|---|
| `stone.x`, `stone.x = 1` | reads and changes the script's variable `x` |
| `stone.F(1)` | calls the function `F` |
| `stone.math`, `stone.storage`… | the native objects |
| `stone.print(…)` or `print(…)` | draws like `>` |
| `stone.eval(e)`, `stone.run(c)` | run StoneScript |

## How values are converted

| Lua | StoneScript |
|---|---|
| `nil` | `null` |
| number, text, boolean | the same |
| list `1..n` | array (a **copy**) |
| another table | object: `t.field`, `t.field = x`, `t.F(a)` |
| function | a value you can call: `f(1)` |

The first position is 1 in Lua and 0 in StoneScript.

## Limits

- Each call can last up to 5 seconds; after that it becomes an error.
- `os.exit` does not exist. The other standard libraries are available.

> [!WARNING]
> The built-in Lua has `io` and `os`: it can read and delete files. Run other
> people's scripts with the same care you would take with any program.
