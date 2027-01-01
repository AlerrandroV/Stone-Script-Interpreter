# Command line

## Running

```sh
mindstone                 # opens the console
mindstone game.ss         # runs in the terminal
mindstone --window game.ss
mindstone game.ss level3  # with an argument, in sys.args
mindstone --text sum.ss 1 2
```

| Option | Does |
|---|---|
| `--window` | opens in a window |
| `--check` | only checks the syntax |
| `--width N`, `--height N` | initial size of the screen |
| `--fps N` | initial frames per second |
| `--seed N` | fixes the random numbers |
| `-I FOLDER` | another folder where imported files are looked for |
| `--storage FOLDER` | where the storage is saved |
| `--no-storage` | storage only in memory |
| `--text` | runs once, [without a screen](ferramentas.md#programs-without-a-screen) |
| `--files FOLDER` | the [folder](ferramentas.md#the-programs-folder) where the script reads and writes files |
| `--` | what comes after it belongs to the script, even if it starts with `-` |
| `--version`, `--help` | version and help |

## Testing without a screen

| Option | Does |
|---|---|
| `--frames N` | runs N frames and prints the final screen as text |
| `--press F:ACTION` | presses an [action](teclado.md#actions-key) in frame F |
| `--audio FILE.wav` | with `--frames`, writes the [sound](som.md) the game would play |
| `--screenshot FILE.bmp` | with `--window` and `--frames`, saves the last frame |
| `--ast`, `--tokens` | show how the script was read |

```sh
mindstone --seed 1 --frames 40 --press 10:down examples/snake.ss
```

If there is a runtime error, the exit code is 1. This is useful for automated
tests.

## mindstone build

Builds an executable with the game inside. See
[Building an executable](distribuir.md).

| Option | Does |
|---|---|
| `-o FILE` | where to save |
| `--name NAME` | name of the game and of its storage folder |
| `--runtime FILE` | the `mindstone` of another system |
| `--terminal` | the game opens in the terminal, not in a window |
| `--text` | a program [without a screen](ferramentas.md#programs-without-a-screen), which runs once |
| `--app` | builds a macOS `.app` |
| `-I FOLDER` | another folder where imported files are looked for |
| `--add PATH` | takes along one more file or a folder for [`file.Read`](distribuir.md#text-files) |
| `--icon FILE` | Android: icon, a square PNG (432x432, for example) |
| `--key FILE` | Android: signing key (PEM) |
| `--package NAME` | Android: identifier of the app |
| `--version-code N` | Android: number of the version |
| `--version-name TEXT` | Android: version shown to the user |

## mindstone image

Turns a PNG into a script that draws it. See [Images](imagens.md).

```sh
mindstone image hero.png
mindstone image walk1.png walk2.png -o walk.ss --width 12
```

| Option | Does |
|---|---|
| `-o FILE` | where to save; without it, the name of the image with `.ss` |
| `--width N` | width in characters, up to 500; without it, a dot for each pixel |
| `--colors N` | number of colors, from 2 to 63 |

## mindstone pkg

Installs [packages](pacotes.md).

| Command | Does |
|---|---|
| `search [TERM]` | searches the index |
| `info NAME` | versions and dependencies |
| `install [NAME[@VERSION]…]` | installs; without names, what is in `packages.cfg` |
| `update [NAME…]` | updates |
| `remove NAME…` | deletes |
| `list` | shows the installed ones |

`-g` uses the global folder, and `--index URL` uses another index.

## Built games

A built executable accepts `--frames`, `--press`, `--seed`, `--width`,
`--height`, `--fps`, `--storage`, `--no-storage`, `--window`, `--terminal`,
`--screenshot`, `--audio`, `--text` and `--files`. The other words, and what comes
after `--`, are the game's [arguments](ferramentas.md#arguments).
