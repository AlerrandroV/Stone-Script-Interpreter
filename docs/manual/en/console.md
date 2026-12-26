# Console

Without a file, `mindstone` opens a console where you try the language line by
line:

```sh
mindstone
```

An expression on its own shows its value. Blocks (`?`, `func`, `for`) end with
an empty line:

```texto
» 1 + 2
3
» func Hello(n)
…   return "Hello, " + n + "!"
…
» Hello(Ana)
"Hello, Ana!"
» .run examples/snake.ss
```

## Commands

| Command | What it does |
|---|---|
| `.help` | shows the help |
| `.vars` | lists the console's variables |
| `.config` | shows the current configuration |
| `.load FILE` | runs a file once, in the console itself |
| `.run FILE` | runs a file as a game |
| `.lua CODE` | runs one line of [Lua](lua.md) |
| `.reset` | deletes variables and functions |
| `.clear` | clears the screen |
| `.quit` | leaves |

> [!TIP]
> The [Android](android.md) app has the same console, in the ⋮ menu.
