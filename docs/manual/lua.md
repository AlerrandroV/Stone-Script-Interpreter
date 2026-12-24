# Lua

<!-- arte: lua 7 -->

O `mindstone` traz o Lua 5.4 embutido, em todos os sistemas. Use-o para o que
o StoneScript não faz bem: tabelas grandes, contas pesadas, bibliotecas.

```stonescript rodar 40x5
var pontos = 0
lua.Run("stone.pontos = stone.pontos + 1")
>`1,1,Pontos: @pontos@
>`1,2,2^10 = @lua.Eval("2^10")@
```

## Do StoneScript para o Lua

| Função | Faz |
|---|---|
| `lua.Run(código)` | roda um trecho e devolve o valor do `return` |
| `lua.Eval(expressão)` | devolve o valor da expressão |
| `lua.Import(nome)` | carrega um módulo, como o `require` |
| `lua.Call(nome, args…)` | chama uma função global do Lua |
| `lua.Get(nome)`, `lua.Set(nome, valor)` | lê e muda uma global do Lua |
| `lua.Console(código)` | expressão ou trecho, como o `.lua` do console |
| `lua.version` | a versão, `"Lua 5.4.7"` |

Há um só estado Lua por jogo, e ele dura enquanto o jogo roda.

## Módulos

```lua
-- util.lua, na pasta do jogo
local M = {}
function M.soma(a, b) return a + b end
function M.recorde() return stone.storage.Get("recorde", 0) end
return M
```

```stonescript trecho
var util = lua.Import("util")
>`1,1,@util.soma(2, 3)@
```

Os módulos são procurados nas [mesmas pastas do import](arquivos.md#onde-os-arquivos-são-procurados),
como `nome.lua`, `nome/init.lua` ou `nome/main.lua`.

## Do Lua para o StoneScript

O global `stone` é o script que chamou o Lua:

| No Lua | Faz |
|---|---|
| `stone.x`, `stone.x = 1` | lê e muda a variável `x` do script |
| `stone.F(1)` | chama a função `F` |
| `stone.math`, `stone.storage`… | os objetos nativos |
| `stone.print(…)` ou `print(…)` | desenha como `>` |
| `stone.eval(e)`, `stone.run(c)` | rodam StoneScript |

## Conversão de valores

| Lua | StoneScript |
|---|---|
| `nil` | `null` |
| número, texto, booleano | o mesmo |
| lista `1..n` | array (uma **cópia**) |
| outra tabela | objeto: `t.campo`, `t.campo = x`, `t.F(a)` |
| função | valor que se chama: `f(1)` |

A primeira posição é 1 no Lua e 0 no StoneScript.

## Limites

- Cada chamada pode durar até 5 segundos; depois vira erro.
- `os.exit` não existe. As outras bibliotecas padrão estão disponíveis.

> [!WARNING]
> O Lua embutido tem `io` e `os`: ele pode ler e apagar arquivos. Rode scripts
> de outras pessoas com o mesmo cuidado que teria com qualquer programa.
