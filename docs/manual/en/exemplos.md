# Example games

The games below come in the project's `examples/` folder. Here they run inside
the page: click a game to play it, and press Esc to give the keyboard back to
the page. The games themselves are in Portuguese.

## Snake

Arrows, WASD or touch turn; Enter starts again. The best score is saved with
[storage](dados.md).

<!-- jogo: snake 40x20 -->

[Code of the snake](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/snake.ss)

## Crypt

A first-person shooter with three levels, monsters and textures, written
entirely in StoneScript. It needs 120 columns, so run it on your computer or in
the Android app:

```sh
mindstone --window examples/cripta.ss
```

| Action | Keyboard | Gamepad |
|---|---|---|
| Walk | WASD or ↑ ↓ | left stick |
| Turn | ← → | right stick |
| Shoot | Space | R2 |
| Run | Shift | L1 |
| Map | Tab | Select/Share |
| Pause | P | Start/Options |
| Sound | M | |

On a touch screen, drag on the left side to walk and on the right side to aim.
Hold ATIRAR (shoot) to keep firing, and drag without letting go to correct your
aim: it turns at half the speed, with more precision. The buttons appear at the
first touch.

[Code of Crypt](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/cripta.ss)

## Isle

An endless map made with [noise](matematica.md#noise-terrain-and-clouds).
Arrows, WASD or dragging move the map, and Enter goes to another world.

<!-- jogo: ilha 64x24 -->

[Code of the isle](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/ilha.ss)

## Sounds

A board of effects and a tune in the six [timbres](som.md#timbres). Inside the
page it would be silent, so run it on your computer or in the app:

```sh
mindstone examples/sons.ss
```

[Code of the sounds](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/sons.ss)

## Piano

A two-octave keyboard to write the music of your games. On a phone, play with
several fingers or slide over the keys.

```sh
mindstone --window examples/piano.ss
```

1. **GRAVAR** (record) starts recording, which counts from the first note.
   Again, it stops. The limit is one minute.
2. **OUVIR** (listen) plays what was recorded.
3. **COPIAR** (copy) puts the code of the music on the clipboard. Paste it into
   your script:

```stonescript
// Made with the mindstone Piano
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

| Action | Keyboard |
|---|---|
| Lower octave | Z S X D C V G B H N J M |
| Upper octave | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Record, listen | Space, Enter |
| Copy, clear | P, L |
| Change the octave | ← → |
| Change the timbre, the rhythm | ↑, ↓ |

The **rhythm** is the precision of the recording: with 0.05 s it follows better
what you played, and with 0.25 s the code is shorter. You can change it and the
timbre after recording. The code holds a single melody: when a note starts, the
earlier ones stop, unless they start together, as a chord.

[Code of the piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

## Hello

The smallest example: text, colors and a key.

<!-- jogo: hello 50x12 -->

## The manual itself

The site of this manual is an example too: menu, search, pages and animations
are scripts in the folder
[site/](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/site).
To run it in the terminal, from the project's source:

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone -I ../docs -I ../examples main.ss
```
