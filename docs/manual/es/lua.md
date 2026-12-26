# Lua

<!-- arte: lua 7 -->

`mindstone` trae Lua 5.4 incorporado, en todos los sistemas. Úsalo para lo que
StoneScript no hace bien: tablas grandes, cálculos pesados, bibliotecas.

```stonescript rodar 40x5
var puntos = 0
lua.Run("stone.puntos = stone.puntos + 1")
>`1,1,Puntos: @puntos@
>`1,2,2^10 = @lua.Eval("2^10")@
```

## De StoneScript a Lua

| Función | Hace |
|---|---|
| `lua.Run(codigo)` | ejecuta un trozo de código y devuelve el valor de su `return` |
| `lua.Eval(expresion)` | devuelve el valor de la expresión |
| `lua.Import(nombre)` | carga un módulo, como `require` |
| `lua.Call(nombre, args…)` | llama a una función global de Lua |
| `lua.Get(nombre)`, `lua.Set(nombre, valor)` | lee y cambia una global de Lua |
| `lua.Console(codigo)` | expresión o código, como `.lua` en la consola |
| `lua.version` | la versión, `"Lua 5.4.7"` |

Hay un solo estado de Lua por juego, y dura mientras el juego se ejecuta.

## Módulos

```lua
-- util.lua, en la carpeta del juego
local M = {}
function M.suma(a, b) return a + b end
function M.record() return stone.storage.Get("record", 0) end
return M
```

```stonescript trecho
var util = lua.Import("util")
>`1,1,@util.suma(2, 3)@
```

Los módulos se buscan en las
[mismas carpetas que import](arquivos.md#dónde-se-buscan-los-archivos), como
`nombre.lua`, `nombre/init.lua` o `nombre/main.lua`.

## De Lua a StoneScript

La global `stone` es el script que llamó a Lua:

| En Lua | Hace |
|---|---|
| `stone.x`, `stone.x = 1` | lee y cambia la variable `x` del script |
| `stone.F(1)` | llama a la función `F` |
| `stone.math`, `stone.storage`… | los objetos nativos |
| `stone.print(…)` o `print(…)` | dibuja como `>` |
| `stone.eval(e)`, `stone.run(c)` | ejecutan StoneScript |

## Cómo se convierten los valores

| Lua | StoneScript |
|---|---|
| `nil` | `null` |
| número, texto, booleano | lo mismo |
| lista `1..n` | array (una **copia**) |
| otra tabla | objeto: `t.campo`, `t.campo = x`, `t.F(a)` |
| función | un valor que se puede llamar: `f(1)` |

La primera posición es la 1 en Lua y la 0 en StoneScript.

## Límites

- Cada llamada puede durar hasta 5 segundos; después se convierte en un error.
- `os.exit` no existe. Las demás bibliotecas estándar están disponibles.

> [!WARNING]
> El Lua incorporado tiene `io` y `os`: puede leer y borrar archivos. Ejecuta
> scripts de otras personas con el mismo cuidado que tendrías con cualquier
> programa.
