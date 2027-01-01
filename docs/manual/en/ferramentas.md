# Tools and files

<!-- arte: ferramentas 7 -->

StoneScript is also good for programs that are not games: a script can take
arguments, write its answer in the terminal and look after files.

## Arguments

The words after the script's name arrive in `sys.args`, a list of texts:

```sh
mindstone --text sum.ss 20 22
```

```stonescript trecho
// sum.ss
var total = 0
for a : sys.args
  total = total + int.Parse(a)
>@total@
```

- Without arguments, the list is empty. `sys.args.Count()` tells how many came.
- An argument with a space goes in quotes: `"Ana Maria"`.
- The options of `mindstone` also work after the script's name. To give the script
  something that starts with `-`, write `--` before it: `sum.ss -- -5 3`.
- Games made with [`build`](distribuir.md) take arguments in the same way.

## Programs without a screen

With `--text`, the script runs **once** and ends. Each `>` becomes a line in the
terminal, and positions and colors are ignored: ``>`1,1,#red,hi`` writes `hi`.

- If there are [network](rede.md) requests, the script keeps running, frame by
  frame, until the answers arrive. `loc.Leave()` ends it earlier.
- A runtime error goes to the error output, and the exit code is 1.
- The output can go to a file: `mindstone --text sum.ss 1 2 > total.txt`.
- `mindstone build --text sum.ss` makes a program like this.

## Reading what is typed

`sys.ReadLine("Name? ")` shows the question, waits for the person to type and gives back
the line as text. The question is optional.

```stonescript trecho
// guess.ss
var secret = rng % 100 + 1
var guess
for i = 1 .. 7
  guess = int.Parse(sys.ReadLine("From 1 to 100: "))
  ?guess = secret
    >You got it!
    break
  ?guess < secret
    >It is higher
  :
    >It is lower
```

- When the input ends, it gives back `null`. That happens at the end of a file, in
  `mindstone --text count.ss < names.txt`, or with Ctrl+D in the terminal.
- It works only with `--text`. In a game, it gives back `null` without waiting: use a
  [text field](interface.md).

## Reading and writing

| Function | Does |
|---|---|
| `file.Read(path)` | gives back the file's text, or `null` if it does not exist; up to 16 MB |
| `file.Write(path, text)` | writes, in place of what was there |
| `file.Append(path, text)` | adds to the end |
| `file.Exists(path)` | tells whether the file exists |
| `file.Size(path)` | the size in bytes |
| `file.Modified(path)` | when it changed, as in `"2027-01-31 08:05:00"` |
| `file.List()`, `file.List(folder)` | the names, in order; the ones of folders end with `/` |
| `file.IsFolder(path)` | tells whether it is a folder |
| `file.MakeFolder(path)` | creates the folder |
| `file.Copy(from, to)` | copies a file or a whole folder |
| `file.Move(from, to)` | moves or renames |
| `file.Delete(path)` | deletes a file or an empty folder |
| `file.Delete(folder, true)` | deletes the folder with everything in it |
| `file.Export(path)` | lets the person choose where to save a copy; `false` if there is no way |

- `Write`, `Append`, `Copy` and `Move` create the folders that are missing.
- `Copy` and `Move` never replace: if the destination already exists, they give back
  `false`. `Delete` also tells whether it worked.
- Failing to write with `Write`, `Append` or `MakeFolder` is a runtime error.
- `file.Export` opens the save window on a computer, the files screen on Android and
  a download in the browser. In text programs, it gives back `false`.

`file.Write` writes on every frame if it is left loose in a game's script. Put it
inside a condition.

## The program's folder

Paths use `/` and are always relative to one folder. The script does not leave it:
`..`, absolute paths and links that lead out are errors.

- **Without an option**, it is a folder that belongs to the program, kept with
  [its data](dados.md#where-it-is-kept). It works on every system, and in games too.
- **With `--files FOLDER`**, it is the folder you choose. This is how a script works
  on your files: `--files .` is the current folder.

Careful: with `--files`, the script can change and delete everything in that folder.
Use it only with a script you trust.

`Read`, `Exists`, `Size`, `Copy` and `Export` also find the files that
[come with the program](arquivos.md#reading-text-files) and the ones that
[`http.Download`](rede.md) brought. Those never change: writing with the same name
creates a copy in the program's folder, and that copy is used from then on.

## An example

Replaces one word with another in every `.txt` of a folder, and keeps the original:

```stonescript trecho
// replace.ss
var text
for name : file.List()
  ?name = ".txt"
    text = string.Join(sys.args[1], string.Split(file.Read(name), sys.args[0]))
    ?file.Copy(name, "before/" + name)
      file.Write(name, text)
      >@name@ done
```

```sh
mindstone --text --files ~/notes replace.ss cat dog
```

## On the phone

The terminal of the [Android app](ide-android.md#terminal-and-console) takes the same
options: `mindstone run --text --files . sum.ss 20 22`. What you type while the program
runs goes to `sys.ReadLine`. Without `--text`, the script
opens as a game and also gets the arguments. Characters such as `*` do not become
lists of files there.
