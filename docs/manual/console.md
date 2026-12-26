# Console

Sem arquivo, o `mindstone` abre um console para testar a linguagem linha por
linha:

```sh
mindstone
```

Uma expressão sozinha mostra o valor. Blocos (`?`, `func`, `for`) terminam com
uma linha vazia:

```texto
» 1 + 2
3
» func Ola(n)
…   return "Olá, " + n + "!"
…
» Ola(Ana)
"Olá, Ana!"
» .run examples/snake.ss
```

## Comandos

| Comando | O que faz |
|---|---|
| `.help` | mostra a ajuda |
| `.vars` | lista as variáveis do console |
| `.config` | mostra a configuração atual |
| `.load ARQUIVO` | executa um arquivo uma vez, no próprio console |
| `.run ARQUIVO` | roda um arquivo como jogo |
| `.lua CÓDIGO` | roda uma linha de [Lua](lua.md) |
| `.reset` | apaga variáveis e funções |
| `.clear` | limpa a tela |
| `.quit` | sai |

> [!TIP]
> O mesmo console existe no app [Android](android.md), no menu ⋮.
