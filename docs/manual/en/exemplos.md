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

## Freedoom

The first level of [Freedoom](https://freedoom.github.io), to walk through: the
real map, with heights, stairs, doors, lifts, textures and light. Each
letter is a square of solid colour, as in Cripta, and the monsters, items and weapons
are drawn with letters, in `figuras.ss`. Over the walls, the floor and the ceiling go
random signs, in a shade different from the background: braille, letters or none. The engine is all StoneScript.
Find the blue key and the exit, with four kinds of monster, four weapons, items
and barrels that explode. It asks for 120 columns and 36 rows:

```sh
mindstone --window examples/freedoom/main.ss
```

| Action | Keyboard | Touch | Gamepad |
|---|---|---|---|
| Walk | WASD or ↑ ↓ | drag on the left | left stick |
| Turn | ← → or Q, E | drag on the right | right stick |
| Open, call the lift | Space | ABRIR (open) | A |
| Run | Shift | | L1 |
| Fire | F or Ctrl | hold ATIRAR (fire) and drag to aim | R2 |
| Change weapon | 1 to 4, or Tab | ARMA (weapon) | Y |
| Change the background | V | FUNDO (background) | X |

The map and the colour of the walls come from Freedoom's file, through the converter
`tools/freedoom.py`, and follow its licence, which is in the game's folder.

[Code of Freedoom](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/freedoom/main.ss)

## Blocks

Fit the falling pieces together and complete lines. Everything on the screen is
drawn with [braille](imagens.md) dots: each block has 8x8 dots, the piece slides
dot by dot and a complete line turns into dust. It asks for 84 columns and 42
rows on a computer; on a phone, it is played upright.

```sh
mindstone --window examples/blocos.ss
```

| Action | Keyboard | Touch | Gamepad |
|---|---|---|---|
| Move | ← → | drag sideways | d-pad |
| Go down | ↓ | drag down | ↓ |
| Rotate | ↑, Z the other way | a tap | A, B the other way |
| Drop | Space | flick down | ↑ |
| Hold the piece | C | tap GUARDA (hold) | L1 |
| Pause | P | tap PONTOS (score) | Start/Options |
| Music | M | while paused, at the bottom | Select/Share |

The dotted outline shows where the piece will land. Every ten lines the level
goes up and the pieces fall faster. The script builds its own images, with
[`image.New`](imagens.md#the-text-of-the-image).

[Code of the blocks](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/blocos.ss)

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
2. A window asks for the name of the song. **OUVIR** (listen) plays what was
   recorded, **DESCARTAR** (discard) throws it away and **SALVAR** (save) keeps
   it in a WAV file.
3. **MÚSICAS** (songs) opens all the ones you saved, to listen, rename, copy the
   code, export or delete.

### Taking the music to your game

| | WAV | Code |
|---|---|---|
| What it is | the exact sound of what you played | an `audio.Notes([…])` |
| How it gets out | **EXPORTAR** (export) opens the system's save screen; in the browser, it downloads the file | **CÓDIGO** (code) copies it; paste it into your script |
| In the game | put the file in the project and use `audio.Load("theme.wav")` | nothing else |
| Size | about 5 MB a minute | a few lines |

In the Android app, open the project of the game and bring the file with
**Importar** (import), in the ☰ menu. The code looks like this:

```stonescript
// Made with the mindstone Piano
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

### Keys

| Action | Keyboard |
|---|---|
| Lower octave | Z S X D C V G B H N J M |
| Upper octave | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Record, listen | Space, Enter |
| Songs, copy the code | L, P |
| Change the octave | ← → |
| Change the timbre, the rhythm | ↑, ↓ |

The **rhythm** is the precision of the code: with 0.05 s it follows better what
you played, and with 0.25 s it is shorter. You can change it after recording,
and it does not change the WAV. The code holds a single melody: when a note
starts, the earlier ones stop, unless they start together, as a chord.

[Code of the piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

## News

Shows the latest versions of MindStone, fetched from GitHub with [http](rede.md)
and read with [JSON](json.md). Tap or press Enter to refresh. It needs the
internet, so run it on your computer, in the Android app or in a page you build:

```sh
mindstone --window examples/noticias.ss
```

[Code of the news](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/noticias.ss)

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
