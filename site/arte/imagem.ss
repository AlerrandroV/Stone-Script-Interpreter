// Um bloco de cada vez: os oito pontos, as duas cores e o lugar dele na imagem.
var gosma = image.New(ascii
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
var cores = [#5ac85a, #141e28, #287846, #c8faaa]
// Coluna, linha, pontos na ordem do braille, cor dos pontos e do fundo.
var blocos = [
  [1, 0, "00000111", 0, -1], [2, 0, "00101111", 0, -1], [3, 0, "01101111", 0, -1],
  [4, 0, "01101111", 0, -1], [5, 0, "01100111", 0, -1], [6, 0, "00100011", 0, -1],
  [0, 1, "00011111", 0, -1], [1, 1, "11011000", 3, 0], [2, 1, "00001101", 1, 0],
  [3, 1, "00000000", -1, 0], [4, 1, "01100010", 1, 0], [5, 1, "00000000", -1, 0],
  [6, 1, "00000000", -1, 0], [7, 1, "11100011", 0, -1], [0, 2, "11111101", 0, -1],
  [1, 2, "00000000", -1, 0], [2, 2, "00000000", -1, 0], [3, 2, "01001000", 1, 0],
  [4, 2, "00000000", -1, 0], [5, 2, "00000000", -1, 0], [6, 2, "00000011", 0, 2],
  [7, 2, "11111110", 0, -1]
]
var b
b = blocos[time / 24 % blocos.Count()]
var x0 = math.Max(0, (screen.w - 40) / 2)

func Cor(i)
  ?i < 0
    return #1a1a24
  return cores[i]

for i = 0..7
  var px
  var py
  px = i / 3
  py = i % 3
  ?i > 5
    px = i - 6
    py = 3
  var c
  c = Cor(b[4])
  ?string.Equals(string.Sub(b[2], i, 1), "1")
    c = Cor(b[3])
  draw.Bg(x0 + px * 2, 2 + py, c, 2, 1)
>`@x0 + 6@,2,#808090,@b[2]@
draw.Bg(x0 + 6, 4, Cor(b[3]), 2, 1)
>`@x0 + 9@,4,#c8c8d0,pontos
draw.Bg(x0 + 6, 5, Cor(b[4]), 2, 1)
>`@x0 + 9@,5,#c8c8d0,fundo
>`@x0 + 18@,3,#808090,→
draw.Bg(x0 + 24, 2, #23304a, 12, 4)
gosma.Draw(x0 + 26, 3)
>`@x0 + 26 + b[0]@,1,#ffd75f,▼
>`@x0 + 23@,@3 + b[1]@,#ffd75f,►
