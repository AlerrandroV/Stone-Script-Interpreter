# Several files

A game can be split into files. Each one has its own variables and functions.

## import

`import` loads a file and always gives back **the same object**. The file runs
every frame, as part of the script that imported it:

```stonescript trecho
var util = import util        // util.ss, in the same folder
var enemies = import game/enemies

>`1,1,@util.Frame("hi")@
enemies.speed = 2
```

The functions and variables of the file's outer level become members:
`util.Frame`, `enemies.speed`.

## new

`new` creates a **new object** each time. The file runs only once, when it is
created:

```stonescript trecho
// ball.ss
var x = 0
var y = 0
func Move(dx)
  x = x + dx
func ToString()
  return "ball at " + x + "," + y
```

```stonescript trecho
// main.ss
var a = new ball
var b = new ball
a.Move(1)
b.Move(2)
>`1,1,@a@
>`1,2,@b@
```

`ToString()` tells how the object looks when it becomes text.

| | `import` | `new` |
|---|---|---|
| Objects | only one | a new one each time |
| The body runs | every frame | once |
| Good for | libraries, screens | enemies, shots |

## Where files are looked for

In this order:

1. the folder of the script that imports;
2. the folder of the main script;
3. its `Stonescript` and `packages` subfolders;
4. the folders given with `-I`;
5. the global [packages](pacotes.md) folder.

In each one, `import name` tries `name.ss`, `name.txt`, `name.stone` and
`name/main.ss`. Importing in a circle is an error.

## Reading text files

`file.Read` gives back the contents of a text file from the same folders, or
`null` if it does not exist. `file.Exists` only tells whether it exists:

```stonescript trecho
var NL = ascii


asciiend
var level = string.Split(file.Read("levels/1.txt"), NL)
```

The path uses `/`, is relative and cannot have `..`. To write, see
[Tools and files](ferramentas.md#reading-and-writing). When you build the game, files whose whole path is
written in the script go along by themselves; for the others, see
[Text files](distribuir.md#text-files).
