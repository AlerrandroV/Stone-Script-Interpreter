// A capa: o nome do projeto, estrelas que passam e uma pedra que gira.
config.height = 17
var GRANDE = ascii
██   ██ ██ ██   ██ ██████  ███████ ████████  ██████  ██   ██ ███████
███ ███ ██ ███  ██ ██   ██ ██         ██    ██    ██ ███  ██ ██
███████ ██ ██ █ ██ ██   ██ ███████    ██    ██    ██ ██ █ ██ █████
██ █ ██ ██ ██  ███ ██   ██      ██    ██    ██    ██ ██  ███ ██
██   ██ ██ ██   ██ ██████  ███████    ██     ██████  ██   ██ ███████
asciiend
var PEQUENO = ascii
█▄ ▄█ █ █▄ █ █▀▄ ▄▀▀ ▀█▀ ▄▀▄ █▄ █ █▀▀
█ ▀ █ █ █ ▀█ █ █ ▀▀▄  █  █ █ █ ▀█ █▀
▀   ▀ ▀ ▀  ▀ ▀▀  ▀▀   ▀   ▀  ▀  ▀ ▀▀▀
asciiend
var NL = ascii


asciiend
var estrelas = []
var cantos = [[1, 0, 0], [-1, 0, 0], [0, 1.25, 0], [0, -1.25, 0], [0, 0, 1], [0, 0, -1]]
var arestas = [[0, 2], [0, 3], [1, 2], [1, 3], [4, 2], [4, 3], [5, 2], [5, 3], [0, 4], [4, 1], [1, 5], [5, 0]]

?loc.begin
  for i = 1..46
    estrelas.Add([rng % 1000, rng % 17, 1 + rng % 3])

func Estrelas()
  for e : estrelas
    var x = (e[0] + 4000 - time * e[2] / 6) % screen.w
    ?e[2] = 3
      >`@x@,@e[1]@,#8888aa,·
    :
      >`@x@,@e[1]@,#3c3c55,.

// Um octaedro em arame, girando, com as linhas da frente mais claras.
func Pedra(cx, cy, tamanho)
  var a = time * 0.04
  var pontos = []
  for c : cantos
    var x = c[0] * math.Cos(a) + c[2] * math.Sin(a)
    var z = c[2] * math.Cos(a) - c[0] * math.Sin(a)
    pontos.Add([cx + x * tamanho * 2, cy + c[1] * tamanho * 0.9 + z * tamanho * 0.25, z])
  for r : arestas
    var p = pontos[r[0]]
    var q = pontos[r[1]]
    var cor = #5a4a24
    var glifo = "·"
    ?p[2] + q[2] > 0
      cor = #ffd75f
      glifo = "•"
    for i = 0..9
      var t = i / 9.0
      >`@math.RoundToInt(math.Lerp(p[0], q[0], t))@,@math.RoundToInt(math.Lerp(p[1], q[1], t))@,@cor@,@glifo@

Estrelas()
var arte
var w
arte = GRANDE
w = 69
?screen.w < 72
  arte = PEQUENO
  w = 37
var x0
var y0
x0 = (screen.w - w) / 2
y0 = 11
Pedra(screen.w / 2, 5, 3.6)
// O brilho corre pelas letras: uma faixa clara por cima do nome.
>`@x0@,@y0@,#d7a83f,@arte@
var linhas
linhas = string.Split(arte, NL)
var faixa
faixa = time % 150
for y = 0 .. linhas.Count() - 1
  var de
  de = faixa - y
  ?de >= 0 & de + 3 <= string.Size(linhas[y])
    >`@x0 + de@,@y0 + y@,#fff3c4,@string.Sub(linhas[y], de, 3)@
