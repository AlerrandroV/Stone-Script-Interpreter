// Sons: uma mesa de efeitos e uma música, tudo feito de números com `audio`.
//
// Toque ou clique num botão, aperte 1 a 8, ou escolha com as setas e aperte
// Enter ou Espaço. A música passa sozinha pelos seis timbres.
config.title = "Sons"
config.width = 48
config.height = 19
config.fps = 30
config.border = false

var NOMES = ["tiro", "moeda", "pulo", "explosão", "pi", "música", "timbre", "bits"]
var TIMBRES = ["chip", "lead", "bass", "pluck", "pad", "bell"]
var BITS = [8, 16, 32]
var MELODIA = ["A3", "C4", "E4", "A4", ["C4", "E4", "G4"], 0, "G4", "E4", "F3", "A3", "C4", "F4", ["B3", "D4", "G4"], 0, "D4", "B3"]

var W = 48
var ONDA_Y = 11   // a linha do meio da onda
var escolhido = 5
var timbre = 0
var qual = 1      // posição em BITS
var tocando = false
var som           // o último som, que aparece desenhado
var musica
var pontos = []
var apertado
var amostras
var v
var bx
var by
var cor

// Nada aqui vem de arquivo: são frequências em Hz, notas e dígitos.
func Efeito(n)
  ?n = 0
    return audio.Frequencies([1800, 1300, 900, 600, 380, 220], 0.025)
  :?n = 1
    return audio.Notes(["B5", "E6", "E6"], 0.07, "chip")
  :?n = 2
    return audio.Frequencies([200, 250, 315, 400, 500, 630, 800], 0.025, "triangle")
  :?n = 3
    return audio.Note("C2", 0.9, "estouro")
  return audio.Digits("314159265358979", 110, 0.1)

// Guarda a altura de 48 pontos do começo da onda, de -1 a 1.
func Desenha()
  pontos.Clear()
  amostras = som.Samples()
  for i = 0 .. W - 1
    v = amostras[i * 10 + 300]
    ?som.bits = 8
      v = (v - 128) / 128.0
    :?som.bits = 16
      v = v / 32768.0
    pontos.Add(v)

func Toca(novo)
  som = novo.Convert(BITS[qual])
  som.volume = 0.4
  som.Play()
  Desenha()

func Musica()
  musica = audio.Notes(MELODIA, 0.16, TIMBRES[timbre]).Convert(BITS[qual])
  musica.volume = 0.7
  musica.Play()
  som = audio.Note("A3", 0.1, TIMBRES[timbre]).Convert(BITS[qual])
  Desenha()

func Recomeca()
  ?tocando
    musica.Stop()
    Musica()

func Aperta(n)
  escolhido = n
  ?n < 5
    Toca(Efeito(n))
  :?n = 5
    tocando = !tocando
    ?tocando
      Musica()
    :
      musica.Stop()
  :?n = 6
    timbre = (timbre + 1) % 6
    Recomeca()
  :
    qual = (qual + 1) % 3
    Recomeca()

?loc.begin
  audio.AddSynth("estouro", "noise", 0, 0.7, 0, 0.1)

// Quando a melodia acaba, começa de novo no timbre seguinte.
?tocando & !musica.playing
  timbre = (timbre + 1) % 6
  Musica()

apertado = -1
?key = leftBegin
  escolhido = (escolhido + 7) % 8
?key = rightBegin
  escolhido = (escolhido + 1) % 8
?key = upBegin | key = downBegin
  escolhido = (escolhido + 4) % 8
?key = primaryBegin
  apertado = escolhido
for i = 0 .. 7
  ?touch.PressedIn(i % 4 * 12, i / 4 * 3 + 1, 11, 2) | keyboard.Pressed("" + (i + 1))
    apertado = i
?apertado >= 0
  Aperta(apertado)

for i = 0 .. 7
  bx = i % 4 * 12
  by = i / 4 * 3 + 1
  cor = "#8899aa"
  ?i = escolhido
    cor = "#ffd75f"
  >`@bx@,@by@,@cor@,[@i + 1@ @NOMES[i]@]

for x = 0 .. W - 1
  >`@x@,@ONDA_Y@,#24465a,-
?pontos.Count() > 0
  for x = 0 .. W - 1
    >`@x@,@ONDA_Y - math.RoundToInt(pontos[x] * 3)@,#5fd7ff,*

>`0,16,#8899aa,timbre @TIMBRES[timbre]@   @BITS[qual]@ bits   44100 Hz
?tocando
  >`38,16,#5faf5f,tocando
?!audio.available
  >`0,18,#ff8787,sem saída de som
