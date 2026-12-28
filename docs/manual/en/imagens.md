# Images

<!-- arte: imagem 7 -->

MindStone turns an image into code that draws it with characters. Each character
shows a block of 2×4 dots in two colors, that of the dots and that of the
background, chosen to give the least error. The conversion is done once,
beforehand: the game only draws the result.

## Converting

On a computer, with a PNG:

```sh
mindstone image hero.png               # makes hero.ss
mindstone image photo.png --width 60   # 60 characters wide
```

Without `--width`, each pixel becomes a dot: a 32×32 drawing takes 16×8
characters. The other options are in
[Command line](linha-de-comando.md#mindstone-image).

On a phone, tap ☰ and **Importar arquivo** (import file), in the
[project](ide-android.md), and choose the image. The app also takes JPG, WebP
and whatever else Android opens, asks for the name and the width and shows a
preview.

## Drawing

The file that is made is used like any other [module](arquivos.md):

```stonescript trecho
var hero = import hero
hero.Draw(10, 5)
```

| In the module | What it is |
|---|---|
| `Draw(x, y)` | draws the image with its top left corner at `x`, `y` |
| `Draw(x, y, frame)` | draws one of the frames |
| `w`, `h` | width and height in characters |
| `frames` | the number of frames |

The image is in the same layer as `draw.Bg`: behind the components and the
prints (see [Order of the layers](desenho.md#order-of-the-layers)). What goes past the edge
of the screen is cut.

## Animating

Give several images of the same size, one for each frame:

```sh
mindstone image walk1.png walk2.png walk3.png    # makes walk.ss
```

On a phone, choose all of them at once: the order is that of the numbers in the
names. `Draw` goes back to the first frame after the last one, so a number that
grows is enough:

```stonescript rodar 40x6
var slime = image.New(ascii
8 3 2
#5ac85a#141e28#287846#c8faaa
⠀⣠⣴⣶⣶⣦⣄⠀
.AAAAAA.
........
⣸⠛⢰⠀⡆⠀⠀⣇
ADB.B..A
.AAAAAA.
⢿⠀⠀⠒⠀⠀⣀⡿
A..B..AA
.AAAAAC.
⠀⠀⠀⠀⠀⠀⠀⠀
........
........
⣠⣶⢠⠀⡄⠀⣶⣤
ADB.B.AA
..AAAA..
=
asciiend)
draw.Bg(0, 0, #23304a, 40, 6)
slime.Draw((time / 3) % 48 - 8, 2, time / 12)
```

Rows equal to those of the frame before are not written again.

## Sharper drawings

- Each block of 2×4 dots has only two colors. A drawing with up to two in each
  block comes out exactly the same; with more, the similar ones are joined.
- There are up to 63 colors in the whole image. `--colors` uses fewer, and the
  file gets smaller.
- Transparent dots show what is behind them. A block with any transparent dot
  has a single color, the one that suits it best.
- A photo of 60×20 characters takes about 7 KB of code, and about 4 KB in the
  game built for Android.

## The text of the image

The module keeps the image in a text and creates it with `image.New`, which can
also be used directly, as in the example above.

| Function | Does |
|---|---|
| `image.New(text)` | creates an image, with `Draw`, `w`, `h` and `frames` |

The text starts with the width, the height and the number of frames. The second
line has the colors: the first one is `A`, then `B`, and so on up to `Z`, `a` to
`z`, `0` to `9` and `*`. After that, each row of the image is three lines: the
dots, in braille characters, the color of the dots and that of the background.
`.` is transparent, and `=` repeats the row of the frame before.

The maximum is 500×500 characters per frame. A text with an error stops the
script and shows its line.

## Where it appears

| Where | The dots |
|---|---|
| Window, browser and Android | square, with no space between them |
| Terminal | those of the terminal's font, usually round |

Braille characters written in a text stay round everywhere.
