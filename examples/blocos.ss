// Blocos: encaixe as peças e complete linhas. Tudo na tela é braille.
//
// Teclado:  ← → movem, ↓ desce, ↑ gira, Z gira ao contrário, espaço derruba,
//           C guarda a peça, P pausa, M liga e desliga a música.
// Toque:    arraste para os lados, toque para girar, arraste para baixo para
//           descer e jogue o dedo para baixo para derrubar. GUARDA é um botão.
// Controle: direcional, A e B giram, ↑ derruba, L1 guarda, Start pausa.
//
// Cada caractere braille tem 2x4 pontos em duas cores. Aqui eles são pixels:
// um bloco do jogo tem 8x8, a peça cai ponto a ponto, e o que explode vira
// poeira de um ponto só. Nenhuma imagem vem de fora: Pinta() faz todas.
var ALTO = sys.isMobile       // em pé, com os botões embaixo
config.title = "Blocos"
config.fps = 60
config.border = false
config.background = #0a0b18
config.width = 84
config.height = 42
?ALTO
  config.width = 44
  config.height = 50
  config.orientation = "vertical"

var COMO = "Enter "           // o que o jogador faz para seguir
var W = 84
var H = 42
var PX = 22                   // o canto do poço, em caracteres
var PY = 1
?ALTO
  COMO = "Um toque "
  W = 44
  H = 50
  PX = 2
  PY = 6

var NL = ascii


asciiend
var TAU = 6.2831853
var LETRAS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789*"
var BRAILLE = "⠀⠁⠂⠃⠄⠅⠆⠇⠈⠉⠊⠋⠌⠍⠎⠏⠐⠑⠒⠓⠔⠕⠖⠗⠘⠙⠚⠛⠜⠝⠞⠟⠠⠡⠢⠣⠤⠥⠦⠧⠨⠩⠪⠫⠬⠭⠮⠯⠰⠱⠲⠳⠴⠵⠶⠷⠸⠹⠺⠻⠼⠽⠾⠿⡀⡁⡂⡃⡄⡅⡆⡇⡈⡉⡊⡋⡌⡍⡎⡏⡐⡑⡒⡓⡔⡕⡖⡗⡘⡙⡚⡛⡜⡝⡞⡟⡠⡡⡢⡣⡤⡥⡦⡧⡨⡩⡪⡫⡬⡭⡮⡯⡰⡱⡲⡳⡴⡵⡶⡷⡸⡹⡺⡻⡼⡽⡾⡿⢀⢁⢂⢃⢄⢅⢆⢇⢈⢉⢊⢋⢌⢍⢎⢏⢐⢑⢒⢓⢔⢕⢖⢗⢘⢙⢚⢛⢜⢝⢞⢟⢠⢡⢢⢣⢤⢥⢦⢧⢨⢩⢪⢫⢬⢭⢮⢯⢰⢱⢲⢳⢴⢵⢶⢷⢸⢹⢺⢻⢼⢽⢾⢿⣀⣁⣂⣃⣄⣅⣆⣇⣈⣉⣊⣋⣌⣍⣎⣏⣐⣑⣒⣓⣔⣕⣖⣗⣘⣙⣚⣛⣜⣝⣞⣟⣠⣡⣢⣣⣤⣥⣦⣧⣨⣩⣪⣫⣬⣭⣮⣯⣰⣱⣲⣳⣴⣵⣶⣷⣸⣹⣺⣻⣼⣽⣾⣿"
var BITS = [1, 8, 2, 16, 4, 32, 64, 128]          // o bit de cada ponto: x + 2y
var TONS = [0, 1, 33, 149, 157, 189, 253, 255]     // de vazio a cheio

// ------------------------------------------------------------------ peças

var CORES = [#25c4ea, #f4c430, #b45cf2, #4fd65c, #f24d5e, #4b7bff, #ff9438]
// O lado da caixa em que a peça gira e as células dela: I O T S Z J L.
var CAIXA = [4, 2, 3, 3, 3, 3, 3]
var FORMAS = [
  [0, 1, 1, 1, 2, 1, 3, 1], [0, 0, 1, 0, 0, 1, 1, 1], [1, 0, 0, 1, 1, 1, 2, 1],
  [1, 0, 2, 0, 0, 1, 1, 1], [0, 0, 1, 0, 1, 1, 2, 1], [0, 0, 0, 1, 1, 1, 2, 1],
  [2, 0, 0, 1, 1, 1, 2, 1]
]
// O relevo de cada peça: a é claro, b é a cor e c é escuro.
var RELEVO = [
  "aaaaaabbabbbbbbcabaaaabcabbbbbbcbbbbbbbcbbccccbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabaaaabcabaabbbcbbccbbbcbbccccbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabaaaabcabbaabbcbbbccbbcbbbccbbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabbbaabcabbaabbcbbbccbbcbbccbbbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabaabbbcabbaabbcbbbccbbcbbbbccbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabaabbbcabaabbbcbbccccbcbbccccbcbbbbbbbcbccccccc",
  "aaaaaabbabbbbbbcabbbaabcabbbaabcbbccccbcbbccccbcbbbbbbbcbccccccc"
]
var MINI = "aabbabbcabbcbbcc"
var SOMBRA = "ee.ee.eee......e........e......ee......e........e......eee.ee.ee"
var GIROS = []                // as células de cada peça em cada giro
var pecas = []                // a imagem de cada peça e giro, feita aos poucos

// --------------------------------------------------------------- desenhista

var dots = []                 // os pontos que Pinta lê: a cor, ou -1
var linhas = []               // o texto da imagem que está sendo feita
var PONTO = []                // cada caractere braille

// Um quadro de w x h caracteres, de dots para linhas. Um bloco de 2x4 pontos
// tem duas cores: ficam as duas que mais aparecem nele.
func Pinta(w, h)
  for cy = 0 .. h - 1
    var a = ""
    var b = ""
    var c = ""
    for cx = 0 .. w - 1
      var o = cy * 8 * w + cx * 2
      var cor = [dots[o], dots[o + 1], dots[o + 2 * w], dots[o + 2 * w + 1], dots[o + 4 * w], dots[o + 4 * w + 1], dots[o + 6 * w], dots[o + 6 * w + 1]]
      var c1 = -1
      var c2 = -1
      var n1 = 0
      var n2 = 0
      var vazios = 0
      for k = 0..7
        var v = cor[k]
        ?v < 0
          vazios++
        :?v ! c1 & v ! c2
          var n = 0
          for j = k..7
            ?cor[j] = v
              n++
          ?n > n1
            c2 = c1
            n2 = n1
            c1 = v
            n1 = n
          :?n > n2
            c2 = v
            n2 = n
      ?vazios = 8
        a = a + PONTO[0]
        b = b + "."
        c = c + "."
        continue
      var m = 0
      for k = 0..7
        ?(vazios > 0 & cor[k] >= 0) | (vazios = 0 & c2 >= 0 & cor[k] = c2)
          m = m + BITS[k]
      a = a + PONTO[m]
      ?vazios > 0
        b = b + string.Sub(LETRAS, c1, 1)
        c = c + "."
      :
        ?c2 < 0
          b = b + "."
        :
          b = b + string.Sub(LETRAS, c2, 1)
        c = c + string.Sub(LETRAS, c1, 1)
    linhas.Add(a)
    linhas.Add(b)
    linhas.Add(c)

func Imagem(w, h, quadros, cores)
  var texto = w + " " + h + " " + quadros + NL + string.Join("", cores) + NL + string.Join(NL, linhas) + NL
  linhas = []
  return image.New(texto)

func Limpa(n)
  dots = []
  for i = 1..n
    dots.Add(-1)

// Põe um relevo de lado x lado pontos em dots, que tem largura larg.
func Carimba(relevo, lado, x, y, larg, primeira)
  for i = 0 .. lado * lado - 1
    var k = string.IndexOf("abcde", string.Sub(relevo, i, 1))
    ?k >= 0
      dots[(y + i / lado) * larg + x + i % lado] = primeira + k

func Claro(c)
  return color.Lerp(c, #ffffff, 0.55)
func Escuro(c)
  return color.Lerp(c, #0a0b18, 0.5)

// A peça inteira em um giro, em quatro alturas: 0, 1, 2 e 3 pontos abaixo.
func Peca(t, g)
  ?pecas[t * 4 + g] ! null
    return pecas[t * 4 + g]
  var lado = CAIXA[t]
  for v = 0..3
    Limpa(lado * 8 * (lado * 8 + 4))
    for i = 0..3
      Carimba(RELEVO[t], 8, GIROS[t][g][i * 2] * 8, GIROS[t][g][i * 2 + 1] * 8 + v, lado * 8, 0)
    Pinta(lado * 4, lado * 2 + 1)
  pecas[t * 4 + g] = Imagem(lado * 4, lado * 2 + 1, 4, [Claro(CORES[t]), CORES[t], Escuro(CORES[t])])
  return pecas[t * 4 + g]

// Quadros de 4x2: os sete blocos, o branco, o cinza e as sete sombras.
func Blocos()
  var cores = []
  for t = 0..8
    var c = #ffffff
    ?t < 7
      c = CORES[t]
    :?t = 8
      c = #565a78
    cores.Add(Claro(c))
    cores.Add(c)
    cores.Add(Escuro(c))
    Limpa(64)
    var r = RELEVO[1]
    ?t < 7
      r = RELEVO[t]
    Carimba(r, 8, 0, 0, 8, t * 3)
    Pinta(4, 2)
  for t = 0..6
    cores.Add(color.Lerp(CORES[t], #0a0b18, 0.25))
    Limpa(64)
    Carimba(SOMBRA, 8, 0, 0, 8, 23 + t)
    Pinta(4, 2)
  return Imagem(4, 2, 16, cores)

func Minis()
  var cores = []
  for t = 0..6
    cores.Add(Claro(CORES[t]))
    cores.Add(CORES[t])
    cores.Add(Escuro(CORES[t]))
    Limpa(16)
    Carimba(MINI, 4, 0, 0, 4, t * 3)
    Pinta(2, 1)
  return Imagem(2, 1, 7, cores)

// Um caractere só, com os 256 desenhos possíveis como quadros: é com ela que
// se acende um ponto em qualquer lugar.
func Poeira(cor)
  for m = 0..255
    linhas.Add(PONTO[m])
    ?m = 0
      linhas.Add(".")
    :
      linhas.Add("A")
    linhas.Add(".")
  return Imagem(1, 1, 256, [cor])

// ------------------------------------------------------------------ letras

var ALFA = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ+!xÍ"
// Cinco linhas de três pontos por letra, cada linha um número de 0 a 7.
var FONTE = ["75557", "26227", "71747", "71717", "55711", "74717", "74757", "71122", "75757", "75717",
  "75755", "65656", "74447", "65556", "74647", "74644", "74557", "55755", "72227", "11157", "55655", "44447", "57755", "75555", "75557", "75744", "75571", "65655", "74717", "72222", "55557", "55552", "55775", "55255", "55222", "71247",
  "02720", "22202", "05250", "12222"]

// Letras de 2x2 caracteres: as linhas 2 e 4 são dobradas, para ficarem altas.
func Fonte(cor)
  for f : FONTE
    Limpa(32)
    for y = 0..6
      var n = int.Parse(string.Sub(f, [0, 1, 1, 2, 3, 3, 4][y], 1))
      for x = 0..2
        ?(n / [4, 2, 1][x]) % 2 = 1
          dots[y * 4 + x] = 0
    Pinta(2, 2)
  return Imagem(2, 2, FONTE.Count(), [cor])

func Escreve(x, y, texto, fonte)
  ?string.Size(texto) = 0
    return
  for i = 0 .. string.Size(texto) - 1
    var k = string.IndexOf(ALFA, string.Sub(texto, i, 1))
    ?k >= 0
      fonte.Draw(x + i * 2, y, k)

func NoMeio(x, y, texto, fonte)
  Escreve(x - string.Size(texto), y, texto, fonte)

// Esquerda, direita, desce, derruba e gira, para os botões da tela de toque.
var ICONES = [
  ".......a.....aaa...aaaaa.aaaaaaa.aaaaaaa...aaaaa.....aaa.......a",
  "a.......aaa.....aaaaa...aaaaaaa.aaaaaaa.aaaaa...aaa.....a.......",
  "........aaaaaaaaaaaaaaaa.aaaaaa..aaaaaa...aaaa....aaaa.....aa...",
  "...aa......aa......aa...aaaaaaaa.aaaaaa...aaaa.....aa...aaaaaaaa",
  "..aaaa.a.aa..aaaaa....aaaa...aaaaa......aa....aa.aa..aa...aaaa.."
]
func Icones()
  for t = 0..4
    Limpa(64)
    Carimba(ICONES[t], 8, 0, 0, 8, 0)
    Pinta(4, 2)
  return Imagem(4, 2, 5, [#ffffff])

// ------------------------------------------------------------------- fundo

// Ondas de pontos que se repetem a cada 28x14 caracteres e 24 quadros.
var ondas = []                // as linhas dos quadros; só as cores mudam
func Ondas()
  for q = 0..23
    var t = TAU * q / 24
    for y = 0..13
      var a = ""
      for x = 0..27
        var u = TAU * x / 28
        var v = TAU * y / 14
        var s = math.Sin(u + t) + math.Sin(v - t) + math.Sin(u + v + 2 * t)
        a = a + PONTO[TONS[math.Clamp(math.FloorToInt(s * 1.5), 0, 5)]]
      ondas.Add(a)
      ondas.Add("AAAAAAAAAAAAAAAAAAAAAAAAAAAA")
      ondas.Add("BBBBBBBBBBBBBBBBBBBBBBBBBBBB")
  ondas = string.Join(NL, ondas)

var fundo
func PintaFundo(n)
  var c = color.Lerp(#14162e, CORES[(n + 4) % 7], 0.32)
  fundo = image.New("28 14 24" + NL + c + #0d0f20 + NL + ondas + NL)

// O fundo do poço: um pontinho em cada canto das células.
func Poco()
  Limpa(64)
  for i = 0..63
    dots[i] = 0
  dots[0] = 1
  Pinta(4, 2)
  return Imagem(4, 2, 1, [#0f1124, #3a3f6b])

// -------------------------------------------------------------------- sons

var sons = []
var musica
var comMusica = storage.Get("musica", true)
func Sons()
  sons = [
    audio.Frequencies([520], 0.02, "square"),
    audio.Frequencies([620, 830], 0.025, "square"),
    audio.Frequencies([190, 120, 70], 0.03, "triangle"),
    audio.Notes(["C5", "E5", "G5", "C6"], 0.05, "chip"),
    audio.Notes(["C5", "E5", "G5", "C6", "E6", "G6", ["C6", "E6", "G6", "C7"], "-", "-"], 0.06, "lead"),
    audio.Notes(["G4", "C5", "E5", "G5", "-", "E5", "G5", "-", "-"], 0.07, "bell"),
    audio.Notes(["E4", "D#4", "D4", "C#4", "C4", "-", "-", "-"], 0.13, "lead"),
    audio.Frequencies([700, 500, 900], 0.03, "triangle")
  ]
  for s : sons
    s.volume = 0.3
  // Oito compassos: Dm, Bb, F, C, Gm, Dm, A e Dm.
  var canto = audio.Notes([
    "D5", 0, "A4", "D5", "F5", "-", "E5", "D5", "Bb4", "-", "D5", "F5", "E5", "D5", "C5", "Bb4",
    "A4", "-", "C5", "F5", "A5", "-", "G5", "F5", "E5", "-", "-", "C5", "D5", "E5", "G5", "-",
    "Bb5", "-", "A5", "G5", "F5", "-", "D5", "-", "A5", "-", "F5", "D5", "F5", "-", "A4", "-",
    "C#5", "-", "E5", "A5", "G5", "F5", "E5", "C#5", "D5", "-", "-", "A4", "D5", "-", 0, 0], 0.15, "chip")
  var graves = []
  for n : [38, 34, 41, 36, 43, 38, 33, 38]
    for k = 0..1
      graves.Add(n)
      graves.Add(n + 12)
      graves.Add(n + 7)
      graves.Add(n + 12)
  var baixo = audio.Notes(graves, 0.15, "bass")
  var prato = audio.Tone("noise", 9000, 0.03)
  var bumbo = audio.Frequencies([150, 85, 50], 0.03, "sine")
  canto.volume = 0.3
  baixo.volume = 0.4
  prato.volume = 0.08
  bumbo.volume = 0.5
  var partes = [[canto, 0], [baixo, 0]]
  for i = 0..31
    ?i % 2 = 0
      partes.Add([bumbo, i * 0.3])
    :
      partes.Add([prato, i * 0.3])
  musica = audio.Mix(partes)
  musica.loop = true
  musica.volume = 0.5

func Toca(n)
  sons[n].Stop()
  sons[n].Play()

func SimNao(v)
  ?v
    return "ligada"
  return "desligada"

func TrocaMusica()
  comMusica = !comMusica
  storage.Set("musica", comMusica)
  Musica(estado = JOGANDO | estado = LIMPANDO)

func Musica(sim)
  musica.Stop()
  ?sim & comMusica
    musica.Play()

// -------------------------------------------------------------------- jogo

var TITULO = 0
var JOGANDO = 1
var LIMPANDO = 2              // linhas completas estão sumindo
var FIM = 3
var PAUSA = 4
var RITMO = [48, 40, 33, 27, 22, 18, 14, 11, 9, 7, 6, 5, 4, 3, 2]  // frames por célula

var estado = TITULO
var desde = 0                 // o frame em que o estado começou
var poco = []                 // 10x20: a peça de cada célula, ou -1
var saco = []                 // as sete peças em ordem sorteada
var fila = []                 // as próximas
var tipo = 0                  // a peça que cai: tipo, giro e lugar
var giro = 0
var x = 3
var y = 0
var guardada = -1
var podeGuardar = true
var relogio = 0               // frames desde que desceu
var parada = 0                // frames encostada no chão
var trocas = 0                // quantas vezes o chão esperou
var pontos = 0
var total = 0                 // linhas
var nivel = 1
var seguidas = 0
var recorde = storage.Get("recorde", 0)
var bateu = false
var cheias = []               // as linhas que estão sumindo
var atrasoX = 0               // caracteres e pontos que faltam deslizar
var atrasoY = 0
var caiu = []                 // quantos caracteres cada linha ainda cai
var grita = ""                // o aviso no meio do poço
var gritaAte = 0
var graos = []                // poeira: [x, y, vx, vy, frames, cor], em pontos
var riscos = []               // o rastro da peça derrubada: [x, y1, y2, cor, frames]
var acesos = []               // os pontos de cada caractere da tela, neste frame
var tocados = []              // quais caracteres têm algum
var corDe = []

func Vai(e)
  estado = e
  desde = time

func Sorteia()
  ?saco.Count() = 0
    saco = [0, 1, 2, 3, 4, 5, 6]
  return saco.RemoveAt(rng % saco.Count())

func Cabe(t, g, px, py)
  var c = GIROS[t][g]
  for i = 0..3
    var cx = px + c[i * 2]
    var cy = py + c[i * 2 + 1]
    ?cx < 0 | cx > 9 | cy > 19
      return false
    ?cy >= 0
      ?poco[cy * 10 + cx] >= 0
        return false
  return true

func Entra(t)
  tipo = t
  giro = 0
  x = 3
  ?t = 1
    x = 4
  y = 0
  ?t = 0
    y = -1
  relogio = 0
  parada = 0
  trocas = 0
  atrasoX = 0
  atrasoY = 0
  ?!Cabe(t, 0, x, y)
    y--
    ?!Cabe(t, 0, x, y)
      Perde()

func Proxima()
  fila.Add(Sorteia())
  podeGuardar = true
  Entra(fila.RemoveAt(0))

func Comeca()
  poco = []
  for i = 0..199
    poco.Add(-1)
  caiu = []
  for i = 0..19
    caiu.Add(0)
  saco = []
  fila = [Sorteia(), Sorteia(), Sorteia(), Sorteia()]
  guardada = -1
  pontos = 0
  total = 0
  nivel = 1
  seguidas = 0
  bateu = false
  grita = ""
  graos = []
  riscos = []
  PintaFundo(1)
  Vai(JOGANDO)
  Proxima()
  Musica(true)

func Perde()
  Vai(FIM)
  Musica(false)
  Toca(6)
  ?pontos > recorde
    recorde = pontos
    bateu = true
    storage.Set("recorde", recorde)

// Mexer encostada no chão dá mais tempo, até 15 vezes.
func Espera()
  ?parada > 0 & trocas < 15
    parada = 0
    trocas++

func Anda(d)
  ?!Cabe(tipo, giro, x + d, y)
    return false
  x = x + d
  atrasoX = atrasoX - d * 4
  Espera()
  Toca(0)
  return true

func Gira(d)
  var g = (giro + d + 4) % 4
  // Se não cabe, tenta ao lado e acima.
  for t : [[0, 0], [-1, 0], [1, 0], [0, -1], [-1, -1], [1, -1], [-2, 0], [2, 0], [0, -2]]
    ?Cabe(tipo, g, x + t[0], y + t[1])
      giro = g
      x = x + t[0]
      y = y + t[1]
      Espera()
      Toca(1)
      return true
  return false

func Desce()
  relogio = 0
  ?!Cabe(tipo, giro, x, y + 1)
    return false
  y++
  parada = 0
  atrasoY = math.Min(atrasoY + 8, 12)
  return true

func Chao()
  var f = y
  ?Cabe(tipo, giro, x, f + 1)
    f++
    ?Cabe(tipo, giro, x, f + 1)
      for i = 1..20
        ?!Cabe(tipo, giro, x, f + 1)
          break
        f++
  return f

func Derruba()
  var f = Chao()
  var c = GIROS[tipo][giro]
  ?f > y
    for i = 0..3
      for k = 0..1
        riscos.Add([PX + (x + c[i * 2]) * 4 + k * 3, PY + math.Max(0, (y + c[i * 2 + 1]) * 2), PY + (f + c[i * 2 + 1]) * 2 - 1, tipo, 10 + k * 3])
  pontos = pontos + (f - y) * 2
  y = f
  atrasoY = 0
  atrasoX = 0
  for i = 0..3
    for k = 1..4
      Grao((PX + (x + c[i * 2]) * 4) * 2 + rng % 8, (PY + (y + c[i * 2 + 1]) * 2) * 4 + 7, (rngf - 0.5) * 2.4, -rngf * 1.2, 14 + rng % 10, tipo)
  Prende()

func Guarda()
  ?!podeGuardar
    return
  var t = guardada
  guardada = tipo
  Toca(7)
  ?t < 0
    Proxima()
  :
    Entra(t)
  podeGuardar = false

func Prende()
  dedo[2] = 0                 // o dedo não arrasta a peça seguinte
  var c = GIROS[tipo][giro]
  var fora = true
  for i = 0..3
    var cy = y + c[i * 2 + 1]
    ?cy >= 0
      fora = false
      poco[cy * 10 + x + c[i * 2]] = tipo
  Toca(2)
  ?fora
    Perde()
    return
  cheias = []
  for l = 0..19
    var n = 0
    for k = 0..9
      ?poco[l * 10 + k] >= 0
        n++
    ?n = 10
      cheias.Add(l)
  ?cheias.Count() = 0
    seguidas = 0
    Proxima()
    return
  Pontua(cheias.Count())
  Vai(LIMPANDO)

func Pontua(n)
  seguidas++
  pontos = pontos + [0, 100, 300, 500, 800][n] * nivel + (seguidas - 1) * 50 * nivel
  total = total + n
  grita = ["", "", "DUPLA", "TRIPLA", "QUADRA!"][n]
  ?n = 1
    ?seguidas > 1
      grita = seguidas + "x"
  ?string.Size(grita) > 0
    gritaAte = time + 70
  ?n = 4
    Toca(4)
  :
    Toca(3)
  ?total / 10 + 1 > nivel
    nivel = total / 10 + 1
    grita = "NÍVEL" + nivel
    gritaAte = time + 90
    Toca(5)
    PintaFundo(nivel)
    // Um anel de poeira que se abre.
    for i = 0..71
      var a = TAU * i / 72
      Grao((PX + 20) * 2, (PY + 20) * 4, math.Cos(a) * 3, math.Sin(a) * 3, 40, (nivel + 4) % 7)

// As linhas cheias se desfazem do meio para as bordas.
func Some()
  var f = time - desde
  ?f < 20
    ?f % 4 = 0
      for l : cheias
        for k : [4 - f / 4, 5 + f / 4]
          var t = poco[l * 10 + k]
          poco[l * 10 + k] = -1
          for i = 1..10
            Grao((PX + k * 4) * 2 + rng % 8, (PY + l * 2) * 4 + rng % 8, (k - 4.5) * 0.25 + (rngf - 0.5) * 2, -0.4 - rngf * 1.8, 30 + rng % 30, t)
    return
  // As de cima descem.
  for l : cheias
    for k = l * 10 + 9 .. 10
      poco[k] = poco[k - 10]
    for k = 0..9
      poco[k] = -1
    for k = l .. 1
      caiu[k] = caiu[k - 1] + 2
    caiu[0] = 0
  Vai(JOGANDO)
  Proxima()

// ------------------------------------------------------------------ poeira

func Grao(gx, gy, vx, vy, vida, cor)
  ?graos.Count() < 320
    graos.Add([gx, gy, vx, vy, vida, cor])

func Acende(gx, gy, cor)
  ?gx < 0 | gy < 0 | gx >= W * 2 | gy >= H * 4
    return
  var c = (gy / 4) * W + gx / 2
  var b = BITS[gx % 2 + gy % 4 * 2]
  var m = acesos[c]
  ?m = 0
    tocados.Add(c)
  ?(m / b) % 2 = 0
    acesos[c] = m + b
  corDe[c] = cor

func Graos()
  ?graos.Count() > 0
    for i = graos.Count() - 1 .. 0
      var g = graos[i]
      g[0] = g[0] + g[2]
      g[1] = g[1] + g[3]
      g[3] = g[3] + 0.09
      g[4] = g[4] - 1
      ?g[4] <= 0
        graos.RemoveAt(i)
      :
        Acende(math.FloorToInt(g[0]), math.FloorToInt(g[1]), g[5])
  for c : tocados
    poeira[corDe[c]].Draw(c % W, c / W, acesos[c])
    acesos[c] = 0
  tocados.Clear()

func Riscos()
  ?riscos.Count() > 0
    for i = riscos.Count() - 1 .. 0
      var r = riscos[i]
      r[4] = r[4] - 1
      ?r[4] <= 0 | r[2] < r[1]
        riscos.RemoveAt(i)
        continue
      // Some de cima para baixo, com menos pontos no começo.
      var de = r[2] - (r[2] - r[1]) * r[4] / 12
      for l = de .. r[2]
        ?l >= r[1]
          poeira[r[3]].Draw(r[0], l, TONS[math.Clamp((l - de) * 5 / (r[2] - de + 1) + 1, 1, 5)])

// ---------------------------------------------------------------- controles

// Segurar repete: depois de 10 frames, um passo a cada 2.
var segura = [0, 0, 0]
func Repete(i, apertado, espera)
  ?!apertado
    segura[i] = 0
    return false
  segura[i] = segura[i] + 1
  return segura[i] = 1 | (segura[i] > espera & segura[i] % 2 = 0)

var dedo = [0, 0, 0, 0, false]  // onde estava, onde encostou, quando e se já moveu

func Botao(i)
  return ALTO & touch.In(i * 9, 46, 8, 4)
func Tocou(i)
  return ALTO & touch.PressedIn(i * 9, 46, 8, 4)

func Controles()
  ?keyboard.Pressed("p") | gamepad.Pressed("start") | (ALTO & touch.PressedIn(11, 0, 14, 6))
    Vai(PAUSA)
    Musica(false)
    return
  ?keyboard.Pressed("c") | keyboard.Pressed("shift") | gamepad.Pressed("l1") | (ALTO & touch.PressedIn(0, 0, 10, 6))
    Guarda()
    return
  ?keyboard.Pressed("up") | keyboard.Pressed("w") | keyboard.Pressed("x") | gamepad.Pressed("a") | Tocou(4)
    Gira(1)
  ?keyboard.Pressed("z") | gamepad.Pressed("b")
    Gira(-1)
  ?Repete(0, keyboard.Down("left") | keyboard.Down("a") | gamepad.Down("left") | Botao(0), 10)
    Anda(-1)
  ?Repete(1, keyboard.Down("right") | keyboard.Down("d") | gamepad.Down("right") | Botao(1), 10)
    Anda(1)
  ?Repete(2, keyboard.Down("down") | keyboard.Down("s") | gamepad.Down("down") | Botao(2), 4)
    ?Desce()
      pontos++
  ?keyboard.Pressed("space") | gamepad.Pressed("up") | Tocou(3)
    Derruba()
    return
  Dedo()

func Dedo()
  ?touch.PressedIn(PX, PY, 40, 40)
    dedo = [touch.x, touch.y, time, touch.y, false]
    return
  ?dedo[2] = 0
    return
  ?touch.Down(0)
    ?touch.x - dedo[0] >= 4
      Anda(1)
      dedo[0] = dedo[0] + 4
      dedo[4] = true
    :?dedo[0] - touch.x >= 4
      Anda(-1)
      dedo[0] = dedo[0] - 4
      dedo[4] = true
    ?touch.y - dedo[1] >= 2 & time - dedo[2] > 10
      ?Desce()
        pontos++
      dedo[1] = dedo[1] + 2
      dedo[4] = true
  :
    var rapido = time - dedo[2] <= 14
    var andou = touch.y - dedo[3]
    dedo[2] = 0
    ?rapido & andou >= 5
      Derruba()
    :?rapido & !dedo[4] & andou < 3
      Gira(1)

func Cai()
  ?Cabe(tipo, giro, x, y + 1)
    relogio++
    ?relogio >= RITMO[math.Min(nivel, RITMO.Count()) - 1]
      Desce()
  :
    parada++
    ?parada > 30
      Prende()

// -------------------------------------------------------------------- tela

func Fundo()
  for l = 0 .. (H - 1) / 14
    for k = 0 .. (W - 1) / 28
      fundo.Draw(k * 28, l * 14, time / 5)

// Luzes que correm em volta do poço.
func Borda()
  var m = 0
  for i = 0..41
    m = [0, 0, 1, 33, 149, 255][((i - time / 3) % 12 + 12) % 12 / 2]
    ?m > 0
      poeira[(nivel + 4) % 7].Draw(PX - 1 + i, PY - 1, m)
      poeira[(nivel + 4) % 7].Draw(PX + 40 - i, PY + 40, m)
    ?i > 0 & i < 41
      m = [0, 0, 1, 33, 149, 255][((i + 6 + time / 3) % 12) / 2]
      ?m > 0
        poeira[(nivel + 4) % 7].Draw(PX - 1, PY - 1 + i, m)
        poeira[(nivel + 4) % 7].Draw(PX + 40, PY + 40 - i, m)

func DesenhaPoco()
  for l = 0..19
    for k = 0..9
      grade.Draw(PX + k * 4, PY + l * 2)
  var resto = 20
  ?estado = FIM
    resto = 20 - (time - desde) / 2
  for l = 0..19
    ?caiu[l] > 0
      caiu[l] = caiu[l] - 1
    for k = 0..9
      var t = poco[l * 10 + k]
      ?t >= 0
        ?l >= resto
          t = 8
        :?estado = LIMPANDO & (time - desde) % 6 < 3
          ?cheias.Contains(l)
            t = 7
        ?l * 2 - caiu[l] >= 0
          bloco.Draw(PX + k * 4, PY + l * 2 - caiu[l], t)

func DesenhaPeca()
  var f = Chao()
  var c = GIROS[tipo][giro]
  ?f > y
    for i = 0..3
      ?f + c[i * 2 + 1] >= 0
        bloco.Draw(PX + (x + c[i * 2]) * 4, PY + (f + c[i * 2 + 1]) * 2, 9 + tipo)
  // Desliza até o lugar, alguns pontos por frame.
  ?atrasoY > 0
    atrasoY = math.Max(0, atrasoY - 2 - nivel / 4)
  ?atrasoX > 0
    atrasoX = atrasoX - math.Min(2, atrasoX)
  :?atrasoX < 0
    atrasoX = atrasoX + math.Min(2, -atrasoX)
  var py = y * 8 - atrasoY
  Peca(tipo, giro).Draw(PX + x * 4 + atrasoX, PY + math.FloorToInt(py / 4.0), ((py % 4) + 4) % 4)
  ?PY > 1
    fundo.Draw(0, PY - 14, time / 5)

func Mini(t, mx, my)
  ?t < 0
    return
  var c = GIROS[t][0]
  for i = 0..3
    mini.Draw(mx + (4 - CAIXA[t]) + c[i * 2] * 2, my + c[i * 2 + 1] - (4 - CAIXA[t]) / 4, t)

// Um retângulo que tapa também os pontos de trás: draw.Bg só troca o fundo.
var tampas = []
func Tapa(px, py, w, h, cor)
  for t : tampas
    ?t[0] = w & t[1] = h & string.Equals(t[2], cor)
      t[3].Draw(px, py)
      return
  Limpa(w * h * 8)
  for i = 0 .. w * h * 8 - 1
    dots[i] = 0
  Pinta(w, h)
  tampas.Add([w, h, cor, Imagem(w, h, 1, [cor])])

func Painel(px, py, w, h, nome)
  Tapa(px, py, w, h, #12142a)
  >`@px + 1@,@py@,#8088b8,@nome@

func Paineis()
  ?ALTO
    Painel(0, 0, 10, 5, "GUARDA")
    Mini(guardada, 1, 2)
    Painel(11, 0, 14, 5, "PONTOS")
    NoMeio(18, 2, "" + pontos, branca)
    >`12,4,#8088b8,NV @nivel@
    >`18,4,#8088b8,LN @total@
    Painel(26, 0, 18, 5, "PRÓXIMAS")
    Mini(fila[0], 27, 2)
    Mini(fila[1], 35, 2)
    return
  Painel(2, 1, 17, 6, "GUARDA")
  Mini(guardada, 6, 3)
  Painel(2, 8, 17, 5, "PONTOS")
  NoMeio(10, 10, "" + pontos, branca)
  Painel(2, 14, 17, 5, "RECORDE")
  NoMeio(10, 16, "" + math.Max(recorde, pontos), dourada)
  Painel(2, 20, 17, 5, "LINHAS")
  NoMeio(10, 22, "" + total, branca)
  Painel(2, 26, 17, 5, "NÍVEL")
  NoMeio(10, 28, "" + nivel, branca)
  Painel(65, 1, 17, 16, "PRÓXIMAS")
  for i = 0..3
    Mini(fila[i], 69, 3 + i * 3 + math.Sign(i))
  Painel(65, 29, 17, 12, "TECLAS")
  var ajuda = ["← →  move", "↓    desce", "↑ Z  gira", "esp. derruba", "C    guarda", "P    pausa", "M    música"]
  for i = 0..6
    >`66,@31 + i@,#5c6390,@ajuda[i]@

func Botoes()
  ?!ALTO
    return
  ?estado = PAUSA
    Tapa(0, 47, 44, 3, #1b1e3c)
    >`10,48,#ffffff,Ligar/desligar a música
    return
  for i = 0..4
    var c = #1b1e3c
    ?Botao(i)
      c = CORES[(i + 2) % 7]
    Tapa(i * 9, 47, 8, 3, c)
    botoes.Draw(i * 9 + 2, 47, i)

func Aviso(l1, l2, l3)
  Tapa(PX + 2, PY + 14, 36, 11, #0a0b18)
  NoMeio(PX + 20, PY + 16, l1, dourada)
  >`@PX + 20 - string.Size(l2) / 2@,@PY + 20@,#ffffff,@l2@
  ?time / 30 % 2 = 0
    >`@PX + 20 - string.Size(l3) / 2@,@PY + 22@,#8088b8,@l3@

// O título é feito com os blocos do jogo, que caem um a um.
func Titulo()
  Fundo()
  var nome = "BLOCOS"
  var n = 0
  for i = 0..5
    var f = FONTE[string.IndexOf(ALFA, string.Sub(nome, i, 1))]
    var ox = i * 14 + 1
    var oy = 10
    ?ALTO
      ox = i % 3 * 14 + 2
      oy = 8 + i / 3 * 12
    for l = 4..0
      var v = int.Parse(string.Sub(f, l, 1))
      for k = 0..2
        ?(v / [4, 2, 1][k]) % 2 = 1
          n++
          // Cai acelerando e chega a tempo.
          var falta = math.Max(0, 26 + n - (time - desde))
          bloco.Draw(ox + k * 4, oy + l * 2 - falta * falta / 12, (i * 3 + 4) % 7)
          ?falta = 1
            Grao((ox + k * 4 + 2) * 2, (oy + l * 2 + 2) * 4, (rngf - 0.5) * 3, -rngf * 2, 30, (i * 3 + 4) % 7)
  var b = 27
  ?ALTO
    b = 36
  ?recorde > 0
    NoMeio(W / 2, b, "RECORDE", branca)
    NoMeio(W / 2, b + 3, "" + recorde, dourada)
  ?time / 30 % 2 = 0
    ?ALTO
      >`@W / 2 - 9@,@b + 8@,#ffffff,Toque para começar
    :
      >`@W / 2 - 9@,@b + 8@,#ffffff,Enter para começar

func Desenha()
  Fundo()
  draw.Bg(PX - 1, PY - 1, #0a0b18, 42, 42)
  Borda()
  DesenhaPoco()
  Riscos()
  ?estado = JOGANDO | estado = PAUSA
    DesenhaPeca()
  Paineis()
  Botoes()

// O aviso no meio do poço sobe piscando, por cima da poeira.
func Grita()
  ?gritaAte > time
    var sobe = (90 - (gritaAte - time)) / 12
    ?time / 4 % 2 = 0
      NoMeio(PX + 20, PY + 14 - sobe, grita, branca)
    :
      NoMeio(PX + 20, PY + 14 - sobe, grita, dourada)

// ------------------------------------------------------------------ começo

var bloco
var mini
var grade
var botoes
var poeira = []
var branca
var dourada
func Prepara()
  for i = 0..255
    PONTO.Add(string.Sub(BRAILLE, i, 1))
  for t = 0..6
    var c = FORMAS[t]
    var giros = []
    for g = 0..3
      giros.Add(c)
      var d = []
      for i = 0..3
        d.Add(CAIXA[t] - 1 - c[i * 2 + 1])
        d.Add(c[i * 2])
      c = d
      pecas.Add(null)
    GIROS.Add(giros)
  for i = 1 .. W * H
    acesos.Add(0)
    corDe.Add(0)
  bloco = Blocos()
  mini = Minis()
  grade = Poco()
  botoes = Icones()
  for c : CORES
    poeira.Add(Poeira(Claro(c)))
  branca = Fonte(#f4f6ff)
  dourada = Fonte(#ffd75f)
  Ondas()
  PintaFundo(1)
  Sons()
?loc.begin
  Prepara()

// ---------------------------------------------------------------- cada frame

// Uma imagem por frame, para nenhuma peça engasgar quando aparece.
?time < 28
  Peca(time / 4, time % 4)
?keyboard.Pressed("m") | gamepad.Pressed("select")
  TrocaMusica()

var ok
ok = key = primaryBegin | keyboard.Pressed("enter") | keyboard.Pressed("space") | gamepad.Pressed("start") | touch.Pressed()
?estado = TITULO
  Titulo()
  ?ok & time - desde > 10
    Comeca()
:?estado = PAUSA
  Desenha()
  Aviso("PAUSA", "Música: " + SimNao(comMusica), COMO + "continua")
  ?ALTO & touch.PressedIn(0, 46, 44, 4)
    TrocaMusica()
  :?(ok | keyboard.Pressed("p")) & time > desde
    Vai(JOGANDO)
    Musica(true)
:?estado = FIM
  Desenha()
  ?time - desde > 50
    ?bateu
      Aviso("FIM", "Novo recorde: " + pontos, COMO + "joga de novo")
    :
      Aviso("FIM", pontos + " pontos", COMO + "joga de novo")
    ?ok
      Comeca()
:
  ?estado = LIMPANDO
    Some()
  :
    Controles()
    ?estado = JOGANDO
      Cai()
  Desenha()
Graos()
?estado = JOGANDO | estado = LIMPANDO
  Grita()
