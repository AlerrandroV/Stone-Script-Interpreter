// Ilha: um mapa sem fim feito com math.Fractal.
//
// Setas, WASD ou o direcional do controle andam; no toque ou com o mouse,
// arraste o mapa. Enter ou Espaço vai para outro mundo.
config.title = "Ilha"
config.width = 64
config.height = 24
config.fps = 30
config.border = false

var W = 64
var H = 24
var TINTAS = ["#1b3a6b", "#2f6db5", "#e3d08a", "#5fae4b", "#2f7a3a", "#8d8f98", "#ffffff"]
var LETRAS = ["~", "-", ".", ",", "%", "^", "A"]
var ALTURAS = [-0.18, 0, 0.05, 0.2, 0.34, 0.46]  // onde cada terreno termina

var mundo = 0       // some um número às coordenadas e o mapa é outro
var px = 0.0        // onde a câmera está
var py = 0.0
var dx = 0.0        // aonde ela quer chegar
var dy = 0.0
var dedoX = 0
var dedoY = 0
var inicio = 0
var visto = ""
var trechos = []
var alt
var tipo
var antes
var texto
var de
var ty

func Terreno(altura)
  for i = 0 .. ALTURAS.Count() - 1
    ?altura < ALTURAS[i]
      return i
  return ALTURAS.Count()

func Vista()
  return math.Floor(px) + " " + math.Floor(py) + " " + mundo

// Células vizinhas do mesmo terreno viram um trecho só: [x, y, cor, texto].
func Desenha()
  trechos.Clear()
  for y = 0 .. H - 1
    texto = ""
    antes = -1
    de = 0
    for x = 0 .. W - 1
      alt = math.Fractal((x + math.Floor(px)) * 0.045 + mundo + 0.5, (y + math.Floor(py)) * 0.09 + 0.5, 4)
      tipo = Terreno(alt)
      ?tipo ! antes
        ?x > de
          trechos.Add([de, y, TINTAS[antes], texto])
        texto = ""
        de = x
        antes = tipo
      texto = texto + LETRAS[tipo]
    trechos.Add([de, y, TINTAS[antes], texto])

?key = left
  dx = dx - 1
?key = right
  dx = dx + 1
?key = up
  dy = dy - 0.5
?key = down
  dy = dy + 0.5
?touch.Pressed()
  dedoX = touch.x
  dedoY = touch.y
?touch.Down()
  dx = dx + dedoX - touch.x
  dy = dy + dedoY - touch.y
  dedoX = touch.x
  dedoY = touch.y
?key = primaryBegin
  mundo = mundo + 1000
  inicio = time

// A câmera chega suave ao lugar.
px = math.Lerp(px, dx, 0.25)
py = math.Lerp(py, dy, 0.25)

// Fazer o mapa é o que pesa: só quando ele muda.
?visto ! Vista()
  visto = Vista()
  Desenha()
for t : trechos
  >`@t[0]@,@t[1]@,@t[2]@,@t[3]@

// O título cai e quica.
ty = math.RoundToInt(math.Lerp(-3, 2, math.Ease("outBounce", (time - inicio) / 45.0)))
>`@W / 2 - 9@,@ty@,#yellow,[ ILHA  @math.RoundToInt(px)@, @math.RoundToInt(py)@ ]
