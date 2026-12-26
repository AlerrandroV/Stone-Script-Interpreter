# Consola

Sin un archivo, `mindstone` abre una consola para probar el lenguaje línea por
línea:

```sh
mindstone
```

Una expresión sola muestra su valor. Los bloques (`?`, `func`, `for`) terminan
con una línea vacía:

```texto
» 1 + 2
3
» func Hola(n)
…   return "¡Hola, " + n + "!"
…
» Hola(Ana)
"¡Hola, Ana!"
» .run examples/snake.ss
```

## Comandos

| Comando | Qué hace |
|---|---|
| `.help` | muestra la ayuda |
| `.vars` | lista las variables de la consola |
| `.config` | muestra la configuración actual |
| `.load ARCHIVO` | ejecuta un archivo una vez, en la propia consola |
| `.run ARCHIVO` | ejecuta un archivo como juego |
| `.lua CÓDIGO` | ejecuta una línea de [Lua](lua.md) |
| `.reset` | borra variables y funciones |
| `.clear` | limpia la pantalla |
| `.quit` | sale |

> [!TIP]
> La app de [Android](android.md) tiene la misma consola, en el menú ⋮.
