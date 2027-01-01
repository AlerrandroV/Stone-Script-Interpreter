# Making games on a phone

<!-- arte: ide 7 -->

The MindStone app makes a game from start to finish, without a computer: write,
test, keep versions, publish on GitHub and build the APK. It works on Android
7.0 or newer. The app is in Portuguese; the names of its options appear here as
they are on the screen.

## Projects

Each game is a **project**: a folder with its scripts, files and packages. The
list of projects is the first screen, and the examples are already there. After
updating the app, **Exemplos** (examples), in the list's ⋮ menu, creates a
project with the new version of each one, without touching yours.

- **☰** opens the file tree: create, import, rename, move, duplicate and
  delete. Hold a file to see the options.
- **▶** runs the main file, even with another one open. To change the main
  file, hold it in ☰ and choose **Usar como principal** (use as main).
- **Rodar este arquivo** (run this file), in the ⋮ menu, runs the current tab.

The editor colors the code, opens files in tabs and checks for errors while you
type: tap the bar at the bottom to go to the error.

**Exportar .zip** keeps the project outside the app, and **Importar** accepts
that zip, one made on a computer, or a single script.

**Importar arquivo** (import file), in ☰, brings files from the phone. An image
can become a script that [draws it with characters](imagens.md): choose the name
and the width, see the preview and tap **Criar** (create). To bring the file as it
is, an icon for example, tap **Só copiar** (just copy).

> [!WARNING]
> Uninstalling the app deletes every project. Export the ones you want to keep,
> or publish them on GitHub.

## Versions

**Versões**, in the project's ⋮ menu, keeps the project as it was at each
moment, without internet.

- **Salvar versão** (save version) keeps the marked files and a text of yours.
- Tapping a file shows the lines that came in (`+`) and went out (`−`).
- **Voltar para esta versão** (go back to this version) leaves the project as it
  was. What had not been saved becomes a version first, so nothing is lost.

It is a real git repository: on a computer, `git` opens the exported project
with its history.

## GitHub

On the Versões screen:

- **Publicar no GitHub** creates a repository, private unless you change it, and
  sends every version, with the name and e-mail recorded in them.
- **Enviar** (send) sends the new versions, and **Receber** (receive) brings the
  ones that came from another device. If both sides changed the same part, the
  app asks which one stays.
- **Baixar do GitHub** (download), in the menu of the project list, makes a
  project from one of your repositories or from a link.

To sign in, the app shows a code, which you type on GitHub's site. Your password
does not go through the app.

## Building the game

**Gerar jogo** (build game), in the project's ⋮ menu, makes one of these,
without internet:

| Kind | What it is |
|---|---|
| Android app (`.apk`) | installs on any Android 7 or newer, without MindStone |
| Web page (`.html`) | a single file, which opens in the browser |

A game without Lua is smaller than 1 MB. An error in any file it uses appears
with its line: tap it to open the editor there.

The [sounds](som.md) and the [text files](distribuir.md#text-files) the game
uses go along.

### project.cfg

Your choices are kept in the project's `project.cfg` file:

| Line | Meaning |
|---|---|
| `main = main.ss` | the main file |
| `name`, `version`, `icon` | name, version shown and icon (PNG) |
| `version_code` | grows by itself with each app built |
| `package` | the app's identity; do not change it after sharing the game |
| `add = levels, credits.txt` | extra files and folders for [`file.Read`](distribuir.md#text-files) |
| `processors = arm64` | 64-bit phones only: an even smaller game |

`mindstone build` on a computer reads `add` and `processors` from here.

### The key

Your games are signed with a key created when you build the first app. If it is
lost, the games already installed can no longer be updated. In **Chave de
assinatura** (signing key), in the ⋮ menu, save a copy with a password and keep
it safe: whoever has both can make updates of your games.

## Terminal and console

The [console](console.md) runs StoneScript line by line. The terminal is
Android's shell, or a [real Linux](#linux-in-the-terminal), open in the project's
folder, with these extra commands:

| Command | Does |
|---|---|
| `mindstone run FILE [ARGUMENTS]` | runs the script, with the [arguments](ferramentas.md) in `sys.args` |
| `mindstone run --text FILE [ARGUMENTS]` | runs without a screen and shows in the terminal what it writes; `--files FOLDER` chooses the folder of the files |
| `mindstone check FILE` | looks for errors |
| `mindstone edit FILE` | opens it in the editor |
| `mindstone console` | goes to the console |
| `mindstone pkg …` | installs [packages](pacotes.md) |
| `mindstone build` | builds the app; with `--web`, the page |
| `mindstone linux` | installs [Alpine Linux](#linux-in-the-terminal) and moves the terminal to it; `off` goes back, `remove` deletes it |
| `mindstone storage` | asks for access to the [phone's files](#the-phones-files) |
| `git status`, `git diff`, `git log` | what changed, and the versions |
| `git commit -m "TEXT"` | saves a version with everything that changed |
| `git restore FILE` | undoes the changes to a file |
| `git push`, `git pull`, `git clone LINK` | sends, receives and downloads from GitHub |
| `wget LINK` | downloads a file to the current folder; `-O NAME` chooses the name |
| `curl LINK` | shows the answer of a site; `-o FILE` saves it, and `-X`, `-H`, `-d` and `-I` work as on a computer |

They belong to the app, not to the shell: they do not work with `|`, `>` or
`&&`.

`wget` and `curl` take only `https://` links, and save only inside the project of
the current folder. The `^C` button cancels.

### Linux in the terminal

`mindstone linux` downloads [Alpine Linux](https://alpinelinux.org) (4 MB) and moves
the terminal to it. From then on the terminal opens there. `apk` installs programs,
without root:

```sh
apk search python      # looks for it
apk add python3        # installs it
python3 my_script.py
apk add build-base     # C and C++ compilers
```

The projects are in `~/projects` and the games you build in `~/builds`. The commands
in the table still work; `git`, `wget` and `curl` become Alpine's own, if it has them.
`mindstone linux off` goes back to Android's shell, and `mindstone linux remove`
deletes Alpine and everything installed in it, but not the projects.

- Programs run slower than in Termux, because each access to a file goes through a
  translator, `proot`.
- There are no colors yet, nor full-screen programs such as `vim` and `top`.
- Alpine is not a protection: what you install in it runs with the app's permissions.
  Install only what you know.
- In the projects and in `/sdcard`, `ln` works only with `-s`: Android does not accept hard links.
- It is not part of Android's backup.

### The phone's files

Android hides from the app the files that are not its own, such as the ones in
`/sdcard/Download`. To reach them, type `mindstone storage`, allow the access on the
screen that opens and come back. After that, `ls`, `cp` and `--files` work in `/sdcard`.

Careful: with this access, any script you run in the app can also read, change and
delete those files. The games you build do not get the permission. To take it away,
use Android's settings.

When a game opened by the IDE ends, the console shows its errors and the delay of
the sound: how long it waits in the queue, how long until it is heard, if Android
can tell, and how many times it broke.
