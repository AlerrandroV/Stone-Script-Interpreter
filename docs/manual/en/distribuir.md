# Building an executable

<!-- arte: distribuir 7 -->

```sh
mindstone build game.ss --name "My Game" -o MyGame
```

Out comes a single file, with the game inside. Whoever gets it opens it and
plays, without installing `mindstone`. The game opens in a window, with
keyboard, mouse, touch and gamepad; with `--terminal`, it opens in the terminal.

The build takes the script and everything it imports with `import`, `new`,
`lua.Import("…")` and `require("…")`, packages included. A syntax error cancels
the build.

## Text files

A file written with its whole path, as in
[`file.Read("credits.txt")`](arquivos.md#reading-text-files), goes along by
itself. If it does not exist, the build warns you.

When the path is put together while the game runs, as in
`file.Read("levels/" + n + ".txt")`, say what to take along in the `project.cfg`
file, in the project's folder:

```
add = levels, credits.txt
```

or on the command line:

```sh
mindstone build game.ss --add levels --add credits.txt
```

A folder takes everything in it, except hidden files. The path is the same one
the script uses in `file.Read`.

## Sounds

The WAVs written in [`audio.Load("…")`](som.md#wav-files) go along by themselves
too.

## For another system

Nothing is compiled: the build copies a `mindstone` and attaches the game. To
build the game for another system, give it that system's `mindstone`, downloaded
from the
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases) or
from the CI artifacts:

| Target | `--runtime` | Result |
|---|---|---|
| Linux | Linux's `bin/mindstone` | executable |
| Windows | `mindstone.exe` | `.exe` |
| macOS | macOS's `bin/mindstone` | `.app` |
| [Android](android.md) | `mindstone-VERSION.apk` | signed `.apk` |
| [Browser](web.md) | `mindstone-web.html` | `.html` |

> [!WARNING]
> Release 0.1.0 is older than `build`, and its runtimes are refused. Use the ones
> of the next version or the CI artifacts.

## macOS

The app has no Apple developer signature. If macOS refuses a downloaded app, use
right click → Open, or:

```sh
xattr -dr com.apple.quarantine MyGame.app
```

To share it without this warning, sign and notarize it with your Apple account.

## The game's data

The [storage](dados.md#where-it-is-kept) of each game is in a folder with its
name. Changing `--name` makes the game start without the old data.
