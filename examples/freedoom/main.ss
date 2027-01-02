// Freedoom: a primeira fase, em braille de duas cores por letra. Ande, suba escadas e abra portas.
//
// Teclado: WASD ou setas andam, Q e E ou as setas giram, Shift corre, Espaço abre
// Controle: alavancas andam e giram, L1 corre, A abre
// Toque: a esquerda da tela anda, a direita gira, ABRIR abre
//
// O motor é próprio. O mapa e as texturas são do Freedoom: veja LICENCA.txt.
// A tela é desenhada da frente para trás, pela árvore BSP do mapa: cada coluna
// de pontos guarda o que ainda está livre entre o alto e o baixo. Depois, cada
// letra junta os seus 2x4 pontos em duas cores: a do fundo e a do braille.
config.title = "Freedoom"
config.width = 120
config.height = 35
config.fps = 30
config.border = false
config.background = "#000000"

var MAPA = import mapa
var ARTE = import arte

// ---------------------------------------------------------------- tela

var W = 120              // letras
var H = 34
var PW = 240             // pontos
var PH = 136
var MEIO = 68
var FOCO = 120.0         // 90 graus de visão
var PERTO = 4.0

var BRAILLE = "⠀⠁⠂⠃⠄⠅⠆⠇⠈⠉⠊⠋⠌⠍⠎⠏⠐⠑⠒⠓⠔⠕⠖⠗⠘⠙⠚⠛⠜⠝⠞⠟⠠⠡⠢⠣⠤⠥⠦⠧⠨⠩⠪⠫⠬⠭⠮⠯⠰⠱⠲⠳⠴⠵⠶⠷⠸⠹⠺⠻⠼⠽⠾⠿⡀⡁⡂⡃⡄⡅⡆⡇⡈⡉⡊⡋⡌⡍⡎⡏⡐⡑⡒⡓⡔⡕⡖⡗⡘⡙⡚⡛⡜⡝⡞⡟⡠⡡⡢⡣⡤⡥⡦⡧⡨⡩⡪⡫⡬⡭⡮⡯⡰⡱⡲⡳⡴⡵⡶⡷⡸⡹⡺⡻⡼⡽⡾⡿⢀⢁⢂⢃⢄⢅⢆⢇⢈⢉⢊⢋⢌⢍⢎⢏⢐⢑⢒⢓⢔⢕⢖⢗⢘⢙⢚⢛⢜⢝⢞⢟⢠⢡⢢⢣⢤⢥⢦⢧⢨⢩⢪⢫⢬⢭⢮⢯⢰⢱⢲⢳⢴⢵⢶⢷⢸⢹⢺⢻⢼⢽⢾⢿⣀⣁⣂⣃⣄⣅⣆⣇⣈⣉⣊⣋⣌⣍⣎⣏⣐⣑⣒⣓⣔⣕⣖⣗⣘⣙⣚⣛⣜⣝⣞⣟⣠⣡⣢⣣⣤⣥⣦⣧⣨⣩⣪⣫⣬⣭⣮⣯⣰⣱⣲⣳⣴⣵⣶⣷⣸⣹⣺⣻⣼⣽⣾⣿"
var LETRA = []
var LETRAS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-"
var TINTA = []           // as 32768 cores da tela, como texto
// De cada luz, de 0 a 15, e cada cor das texturas: brilho, azul, verde e
// vermelho num número só, um byte para cada. Somar 8 pontos não transborda.
var SOMBRA = []
var pontos = []          // de cada letra, os 8 pontos dela
var ONDEX = []           // o que a coluna soma na posição de um ponto
var ONDEY = []           // e o que a linha soma
var LONGE = []           // a que distância a linha vê algo um acima ou abaixo dos olhos
var alto = []            // de cada coluna de pontos: o primeiro livre
var baixo = []           // e o primeiro que já não é
var abertas = 0

// ---------------------------------------------------------------- mapa

var X1 = []              // de cada pedaço de parede
var Y1 = []
var X2 = []
var Y2 = []
var TAM = []
var TEXU = []
var FRENTE = []
var ATRAS = []
var LADO = []
var LINHA = []
var QUINA = []           // começa num canto de verdade, e não num corte da árvore?
var NOS = MAPA.NOS
var FOLHAS = MAPA.FOLHAS
var LADOS = MAPA.LADOS
var LINHAS = MAPA.LINHAS
var CHAO = []            // de cada setor
var TETO = []
var PISO = []
var FORRO = []
var CLARO = []
var PAREDE = []          // texturas já abertas, ou null
var CHAPA = []
var movel = []           // [setor, é teto?, aberto, fechado, volta?, estado, espera]
var movelDe = []         // de cada setor: a peça móvel, ou -1
var move = []            // de cada linha: as peças que ela move, ou null
var aoPassar = []        // as linhas que agem quando alguém as cruza

// ---------------------------------------------------------------- jogador

var px = 0.0
var py = 0.0
var pz = 41.0
var ang = 0.0
var co = 1.0
var se = 0.0
var fwd = 0.0
var lado = 0.0
var giro = 0.0
var corre = false
var abre = false
var abriu = false
var olharX = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
var usouToque = false
var aviso = "WASD anda   Q/E gira   Espaço abre"
var avisoT = 150

func Init()
  for i = 0 .. 255
    LETRA.Add(string.Sub(BRAILLE, i, 1))
  InitCores()
  for i = 1 .. W * H * 8
    pontos.Add(0)
  for i = 0 .. PW - 1
    ONDEX.Add(i / 2 * 8 + i % 2)
  for i = 0 .. PH - 1
    ONDEY.Add(i / 4 * W * 8 + i % 4 * 2)
    LONGE.Add(math.RoundToInt(FOCO * 1024 / (MEIO - i - 0.5)))
  for i = 1 .. PW
    alto.Add(0)
    baixo.Add(0)
  for t : ARTE.PAREDES
    PAREDE.Add(null)
  for t : ARTE.PISOS
    CHAPA.Add(null)
  var s = MAPA.SETORES
  for i = 0 .. s.Count() / 7 - 1
    CHAO.Add(s[i * 7])
    TETO.Add(s[i * 7 + 1])
    PISO.Add(s[i * 7 + 2])
    FORRO.Add(s[i * 7 + 3])
    CLARO.Add(s[i * 7 + 4])
    movelDe.Add(-1)
  InitSegs()
  InitMoveis()
  var c = MAPA.COISAS
  for i = 0 .. c.Count() / 5 - 1
    ?c[i * 5 + 3] = 1
      px = c[i * 5] + 0.0
      py = c[i * 5 + 1] + 0.0
      ang = math.ToRad(c[i * 5 + 2])
  pz = CHAO[SetorDe(px, py)] + 41.0

func InitCores()
  for i = 0 .. 32767
    TINTA.Add(color.FromRGB(i / 1024 * 33 / 4, i / 32 % 32 * 33 / 4, i % 32 * 33 / 4))
  for l = 0 .. 15
    var k = (0.3 + l * 0.075) * 31 / 255
    var t = []
    for c : ARTE.CORES
      var r = math.Min(31, math.RoundToInt(color.ToRGB(c)[0] * k))
      var g = math.Min(31, math.RoundToInt(color.ToRGB(c)[1] * k))
      var b = math.Min(31, math.RoundToInt(color.ToRGB(c)[2] * k))
      t.Add((r * 30 + g * 59 + b * 11) / 207 * 16777216 + b * 65536 + g * 256 + r)
    SOMBRA.Add(t)

func InitSegs()
  var s = MAPA.SEGS
  var v = MAPA.VERTICES
  var canto = []
  for i = 1 .. v.Count() / 2
    canto.Add(false)
  for l = 0 .. LINHAS.Count() / 7 - 1
    canto[LINHAS[l * 7]] = true
    canto[LINHAS[l * 7 + 1]] = true
  for i = 0 .. s.Count() / 6 - 1
    var a = s[i * 6] * 2
    var b = s[i * 6 + 1] * 2
    X1.Add(v[a])
    Y1.Add(v[a + 1])
    X2.Add(v[b])
    Y2.Add(v[b + 1])
    var dx = v[b] - v[a] + 0.0
    var dy = v[b + 1] - v[a + 1] + 0.0
    TAM.Add(math.Sqrt(dx * dx + dy * dy))
    var l = s[i * 6 + 3]
    var d = LINHAS[l * 7 + 5 + s[i * 6 + 4]]
    var o = LINHAS[l * 7 + 6 - s[i * 6 + 4]]
    LINHA.Add(l)
    QUINA.Add(canto[s[i * 6]])
    LADO.Add(d)
    TEXU.Add(s[i * 6 + 5] + LADOS[d * 6])
    FRENTE.Add(LADOS[d * 6 + 5])
    ?o < 0
      ATRAS.Add(-1)
    :
      ATRAS.Add(LADOS[o * 6 + 5])

// O teto mais baixo dos vizinhos do setor, ou o chão mais baixo com ele junto.
func Vizinho(s, teto)
  var h = 32000
  ?!teto
    h = CHAO[s]
  for k = 0 .. LINHAS.Count() / 7 - 1
    var a = LINHAS[k * 7 + 5]
    var b = LINHAS[k * 7 + 6]
    ?b >= 0
      a = LADOS[a * 6 + 5]
      b = LADOS[b * 6 + 5]
      ?(a = s) ! (b = s)
        ?b = s
          b = a
        ?teto
          h = math.Min(h, TETO[b])
        :
          h = math.Min(h, CHAO[b])
  return h

func Movel(s, teto, volta)
  ?movelDe[s] < 0
    movelDe[s] = movel.Count()
    ?teto
      movel.Add([s, true, Vizinho(s, true) - 4, TETO[s], volta, 0, 0])
    :
      movel.Add([s, false, Vizinho(s, false), CHAO[s], volta, 0, 0])
  return movelDe[s]

// As linhas que agem, pelo tipo: portas, elevadores e o piso que baixa.
func InitMoveis()
  var s = MAPA.SETORES
  for l = 0 .. LINHAS.Count() / 7 - 1
    var tipo = LINHAS[l * 7 + 3]
    var o = LINHAS[l * 7 + 6]
    var quais = null
    ?o >= 0 & (tipo = 1 | tipo = 26 | tipo = 27 | tipo = 28 | tipo = 117)
      quais = [Movel(LADOS[o * 6 + 5], true, true)]
    :?tipo = 2 | tipo = 23 | tipo = 62 | tipo = 88
      quais = []
      for i = 0 .. s.Count() / 7 - 1
        ?s[i * 7 + 6] = LINHAS[l * 7 + 4]
          quais.Add(Movel(i, tipo = 2, tipo > 23))
      ?tipo = 2 | tipo = 88
        aoPassar.Add(l)
    move.Add(quais)

// Uma textura em três tamanhos, e de cada um [largura, altura, cor dos pontos].
// Os menores servem ao que está longe, que senão viraria chuvisco.
func Abre(t)
  var cores = t[2]
  var tamanhos = []
  var w = t[0]
  var h = t[1]
  var y0 = 3
  for n = 0 .. 2
    var p = []
    for y = y0 .. y0 + h - 1
      var linha = t[y]
      for x = 0 .. w - 1
        p.Add(cores[string.IndexOf(LETRAS, string.Sub(linha, x, 1))])
    tamanhos.Add([w, h, p])
    y0 = y0 + h
    w = math.Max(w / 2, 1)
    h = math.Max(h / 2, 1)
  return tamanhos

func Parede(i)
  ?PAREDE[i] = null
    PAREDE[i] = Abre(ARTE.PAREDES[i])
  return PAREDE[i]

func Chapa(i)
  ?CHAPA[i] = null
    CHAPA[i] = Abre(ARTE.PISOS[i])
  return CHAPA[i]

// ---------------------------------------------------------------- desenho

// Uma tira de parede na coluna x, de y0 até antes de y1. `v` é a linha da
// textura em y0, e `passo` o que ela anda a cada ponto. Dali em diante as contas
// são com inteiros, em 65536 avos: arredondar a cada ponto custaria o dobro.
func Tira(x, y0, y1, tamanhos, u, v, passo, luz)
  ?y0 >= y1
    return
  var t = tamanhos[0]
  ?passo > 3
    t = tamanhos[2]
    u = u / 4
    v = v / 4
    passo = passo / 4
  :?passo > 1.5
    t = tamanhos[1]
    u = u / 2
    v = v / 2
    passo = passo / 2
  var w = t[0]
  var h = t[1]
  var p = t[2]
  var s = SOMBRA[luz]
  var col = math.FloorToInt(u) % w
  var cx = ONDEX[x]
  var vi = math.FloorToInt((v - math.Floor(v / h) * h) * 65536)
  var anda = math.FloorToInt(passo * 65536)
  for y = y0 .. y1 - 1
    pontos[ONDEY[y] + cx] = s[p[vi / 65536 % h * w + col]]
    vi = vi + anda

func Vazio(x, y0, y1)
  ?y0 >= y1
    return
  for y = y0 .. y1 - 1
    pontos[ONDEY[y] + ONDEX[x]] = 0

// O chão ou o teto, na altura `h` a partir dos olhos. Também só com inteiros:
// a distância em 16 avos, e o lugar na textura em 16384 avos.
func Plano(x, y0, y1, t, h, luz)
  ?y0 >= y1
    return
  var perto = t[0][2]
  var medio = t[1][2]
  var longe = t[2][2]
  var cx = ONDEX[x]
  var l = 0
  var z = 0
  var tan = (x - PW / 2 + 0.5) / FOCO
  var rx = math.RoundToInt((co + tan * se) * 512)
  var ry = math.RoundToInt((se - tan * co) * 512)
  var qx = math.FloorToInt(px * 8192)
  var qy = math.FloorToInt(py * 8192)
  var hi = math.RoundToInt(h)
  for y = y0 .. y1 - 1
    z = hi * LONGE[y] / 64
    l = luz - z / 2720
    ?l < 0
      l = 0
    ?z < 2400
      pontos[ONDEY[y] + cx] = SOMBRA[l][perto[(qy + z * ry) / 16384 % 32 * 32 + (qx + z * rx) / 16384 % 32]]
    :?z < 5120
      pontos[ONDEY[y] + cx] = SOMBRA[l][medio[(qy + z * ry) / 32768 % 16 * 16 + (qx + z * rx) / 32768 % 16]]
    :
      z = math.Min(z, 60000)
      pontos[ONDEY[y] + cx] = SOMBRA[l][longe[(qy + z * ry) / 65536 % 8 * 8 + (qx + z * rx) / 65536 % 8]]

func Ceu(x, y0, y1)
  var t = Parede(MAPA.CEU)
  var u = (math.Atan((x - PW / 2) / FOCO) - ang) * 81.5
  Tira(x, y0, y1, t, u, y0 * 0.44, 0.44, 5)

func Seg(i)
  var ax = X1[i] - px
  var ay = Y1[i] - py
  var bx = X2[i] - px
  var by = Y2[i] - py
  // De costas?
  ?ax * by - ay * bx >= 0
    return
  var z1 = ax * co + ay * se
  var z2 = bx * co + by * se
  ?z1 < PERTO & z2 < PERTO
    return
  var s1 = ax * se - ay * co
  var s2 = bx * se - by * co
  var u1 = TEXU[i] + 0.0
  var u2 = u1 + TAM[i]
  var k = 0.0
  ?z1 < PERTO
    k = (PERTO - z1) / (z2 - z1)
    s1 = s1 + (s2 - s1) * k
    u1 = u1 + (u2 - u1) * k
    z1 = PERTO
  ?z2 < PERTO
    k = (PERTO - z2) / (z1 - z2)
    s2 = s2 + (s1 - s2) * k
    u2 = u2 + (u1 - u2) * k
    z2 = PERTO
  var p1 = PW / 2 + s1 * FOCO / z1
  var p2 = PW / 2 + s2 * FOCO / z2
  var x1 = math.Max(0, math.CeilToInt(p1 - 0.5))
  var x2 = math.Min(PW - 1, math.CeilToInt(p2 - 0.5) - 1)
  ?x1 > x2
    return
  // 1/z e u/z andam em linha reta pela tela.
  var iz = 1.0 / z1
  var diz = (1.0 / z2 - iz) / (p2 - p1)
  var uz = u1 / z1
  var duz = (u2 / z2 - uz) / (p2 - p1)
  k = x1 + 0.5 - p1
  iz = iz + diz * k
  uz = uz + duz * k

  var f = FRENTE[i]
  var a = ATRAS[i]
  var d = LADO[i] * 6
  var tc = TETO[f] - pz
  var tf = CHAO[f] - pz
  var clara = CLARO[f] / 16
  // Paredes de um lado são mais claras que as do outro: as quinas aparecem.
  var quina = 0
  ?math.Abs(X2[i] - X1[i]) < math.Abs(Y2[i] - Y1[i])
    quina = 2
  var marcas = LINHAS[LINHA[i] * 7 + 2]
  var desce = LADOS[d + 1]
  var ceu = FORRO[f] < 0
  var forro = null
  ?!ceu & tc > 0
    forro = Chapa(FORRO[f])
  var piso = null
  ?tf < 0 & PISO[f] >= 0
    piso = Chapa(PISO[f])
  var meio = null
  var cima = null
  var base = null
  var ac = 0.0
  var af = 0.0
  var vm = 0.0
  var vc = 0.0
  var vb = 0.0
  ?a < 0
    ?LADOS[d + 4] >= 0
      meio = Parede(LADOS[d + 4])
      vm = tc
      ?marcas / 16 % 2 = 1         // presa no chão
        vm = tf + meio[0][1] * 2
  :
    ac = TETO[a] - pz
    af = CHAO[a] - pz
    ?ac < tc & !(ceu & FORRO[a] < 0) & LADOS[d + 2] >= 0
      cima = Parede(LADOS[d + 2])
      vc = ac + cima[0][1] * 2
      ?marcas / 8 % 2 = 1
        vc = tc
    ?af > tf & LADOS[d + 3] >= 0
      base = Parede(LADOS[d + 3])
      vb = af
      ?marcas / 16 % 2 = 1
        vb = tc
    ?ceu & FORRO[a] < 0
      tc = math.Max(tc, ac)

  // A primeira coluna é mais escura: é o contorno da quina.
  var risco = -1
  ?QUINA[i] & p1 >= 0
    risco = x1
  for x = x1 .. x2
    var t = alto[x]
    var b = baixo[x]
    ?t < b
      var esc = FOCO * iz
      var luz = clara + quina - math.FloorToInt(0.006 / iz)
      ?x = risco
        luz = luz - 5
      luz = math.Clamp(luz, 0, 15)
      var yc = MEIO - math.RoundToInt(tc * esc)
      var yf = MEIO - math.RoundToInt(tf * esc)
      // O teto e o chão deste setor, até a parede.
      var corte = math.Clamp(yc, t, b)
      ?ceu
        Ceu(x, t, corte)
      :?forro ! null
        Plano(x, t, corte, forro, tc, math.Min(clara - 2, 15))
      :
        Vazio(x, t, corte)
      t = corte
      corte = math.Clamp(yf, t, b)
      ?piso ! null
        Plano(x, corte, b, piso, tf, math.Min(clara, 15))
      :
        Vazio(x, corte, b)
      b = corte
      var passo = 0.5 / esc
      var u = uz / iz / 2
      ?a < 0
        ?meio ! null
          Tira(x, t, b, meio, u, (vm + desce) / 2.0 - (MEIO - t) * passo, passo, luz)
        :
          Vazio(x, t, b)
        t = b
      :
        ?ac < tc
          corte = math.Clamp(MEIO - math.RoundToInt(ac * esc), t, b)
          ?cima ! null
            Tira(x, t, corte, cima, u, (vc + desce) / 2.0 - (MEIO - t) * passo, passo, luz)
          :
            Vazio(x, t, corte)
          t = corte
        ?af > tf
          corte = math.Clamp(MEIO - math.RoundToInt(af * esc), t, b)
          ?base ! null
            Tira(x, corte, b, base, u, (vb + desce) / 2.0 - (MEIO - corte) * passo, passo, luz)
          :
            Vazio(x, corte, b)
          b = corte
      alto[x] = t
      baixo[x] = b
      ?t >= b
        abertas--
    iz = iz + diz
    uz = uz + duz

// Algum canto da caixa está na frente, e dentro dos 90 graus?
func Visivel(n)
  var z = 0.0
  var s = 0.0
  var atras = 0
  var esq = 0
  var dir = 0
  for c = 0 .. 3
    var x = NOS[n + 2 + c % 2] - px
    var y = NOS[n + c / 2] - py
    z = x * co + y * se
    s = x * se - y * co
    ?z < PERTO
      atras++
    ?s > z
      dir++
    ?s < -z
      esq++
  return atras < 4 & esq < 4 & dir < 4

func No(n)
  ?abertas <= 0
    return
  ?n >= 32768
    var f = (n - 32768) * 2
    for i = FOLHAS[f + 1] .. FOLHAS[f + 1] + FOLHAS[f] - 1
      Seg(i)
    return
  var b = n * 14
  ?NaDireita(b, px, py)
    No(NOS[b + 12])
    ?Visivel(b + 8)
      No(NOS[b + 13])
  :
    No(NOS[b + 13])
    ?Visivel(b + 4)
      No(NOS[b + 12])

func NaDireita(b, x, y)
  return NOS[b + 2] * (y - NOS[b + 1]) - NOS[b + 3] * (x - NOS[b]) < 0

func Cena()
  for i = 0 .. PW - 1
    alto[i] = 0
    baixo[i] = PH
  abertas = PW
  co = math.Cos(ang)
  se = math.Sin(ang)
  No(NOS.Count() / 14 - 1)

// Os pontos mais claros que a média da letra são o braille, e os outros, o
// fundo. Cada lado fica com a média das suas cores. Escrito por extenso, sem
// laços nem funções, porque roda milhares de vezes por quadro.
func Mostra()
  var i = 0
  for y = 0 .. H - 1
    var x0 = 0
    var fundo = -1
    for x = 0 .. W - 1
      var p0 = pontos[i]
      var p1 = pontos[i + 1]
      var p2 = pontos[i + 2]
      var p3 = pontos[i + 3]
      var p4 = pontos[i + 4]
      var p5 = pontos[i + 5]
      var p6 = pontos[i + 6]
      var p7 = pontos[i + 7]
      i = i + 8
      var s = p0 + p1 + p2 + p3 + p4 + p5 + p6 + p7
      var corte = (s / 134217728 + 1) * 16777216
      var c = 0
      var n = 0
      var b = 0
      ?p0 >= corte
        c = p0
        n = 1
        b = 1
      ?p1 >= corte
        c = c + p1
        n++
        b = b + 8
      ?p2 >= corte
        c = c + p2
        n++
        b = b + 2
      ?p3 >= corte
        c = c + p3
        n++
        b = b + 16
      ?p4 >= corte
        c = c + p4
        n++
        b = b + 4
      ?p5 >= corte
        c = c + p5
        n++
        b = b + 32
      ?p6 >= corte
        c = c + p6
        n++
        b = b + 64
      ?p7 >= corte
        c = c + p7
        n++
        b = b + 128
      ?n > 0
        s = s - c
        >`@x@,@y@,@TINTA[c % 256 / n * 1024 + c / 256 % 256 / n * 32 + c / 65536 % 256 / n]@,@LETRA[b]@
        n = 8 - n
      :
        n = 8
      s = s % 256 / n * 1024 + s / 256 % 256 / n * 32 + s / 65536 % 256 / n
      // As letras vizinhas de mesmo fundo são pintadas de uma vez.
      ?s ! fundo
        ?x > x0
          draw.Bg(x0, y, TINTA[fundo], x - x0, 1)
        x0 = x
        fundo = s
    draw.Bg(x0, y, TINTA[fundo], W - x0, 1)

// ---------------------------------------------------------------- mundo

func SetorDe(x, y)
  var n = NOS.Count() / 14 - 1
  for i = 0 .. 200
    ?NaDireita(n * 14, x, y)
      n = NOS[n * 14 + 12]
    :
      n = NOS[n * 14 + 13]
    ?n >= 32768
      break
  return FRENTE[FOLHAS[(n - 32768) * 2 + 1]]

// Cabe alguém em (x, y)? Ele tem 32 de largura, 56 de altura, e sobe 24.
func Cabe(x, y)
  var v = MAPA.VERTICES
  var chao = CHAO[SetorDe(x, y)]
  ?chao - (pz - 41) > 24 | TETO[SetorDe(x, y)] - chao < 56
    return false
  for l = 0 .. LINHAS.Count() / 7 - 1
    var k = l * 7
    var a = LINHAS[k] * 2
    var b = LINHAS[k + 1] * 2
    var ax = v[a]
    var ay = v[a + 1]
    var bx = v[b]
    var by = v[b + 1]
    ?math.Min(ax, bx) < x + 16 & math.Max(ax, bx) > x - 16 & math.Min(ay, by) < y + 16 & math.Max(ay, by) > y - 16
      // A caixa de 32 de lado toca a linha?
      var dx = bx - ax
      var dy = by - ay
      var longe = math.Abs(dx * (y - ay) - dy * (x - ax))
      ?longe < 16 * (math.Abs(dx) + math.Abs(dy))
        ?LINHAS[k + 6] < 0 | LINHAS[k + 2] % 2 = 1
          return false
        var f = LADOS[LINHAS[k + 5] * 6 + 5]
        var t = LADOS[LINHAS[k + 6] * 6 + 5]
        var fundo = math.Max(CHAO[f], CHAO[t])
        ?fundo - (pz - 41) > 24 | math.Min(TETO[f], TETO[t]) - math.Max(fundo, pz - 41) < 56
          return false
  return true

func Anda()
  var v = 8.0
  ?corre
    v = 15.0
  ang = ang - giro * 0.07
  var dx = (math.Cos(ang) * fwd + math.Sin(ang) * lado) * v
  var dy = (math.Sin(ang) * fwd - math.Cos(ang) * lado) * v
  ?dx ! 0 | dy ! 0
    var x0 = px
    var y0 = py
    ?Cabe(px + dx, py + dy)
      px = px + dx
      py = py + dy
    :?Cabe(px + dx, py)
      px = px + dx
    :?Cabe(px, py + dy)
      py = py + dy
    for l : aoPassar
      var d = Cruza(l, x0, y0, px - x0, py - y0)
      ?d >= 0 & d <= 1
        Aciona(l)
  var alvo = CHAO[SetorDe(px, py)] + 41.0
  // Sobe aos poucos, e cai mais depressa.
  ?pz < alvo
    pz = math.Min(alvo, pz + 8)
  :?pz > alvo
    pz = math.Max(alvo, pz - 14)

func Aciona(l)
  ?LINHAS[l * 7 + 3] = 11
    aviso = "Você chegou ao fim da E1M1!"
    avisoT = 300
  ?move[l] ! null
    for m : move[l]
      movel[m][5] = 1

// A que distância quem está em (x, y) cruza a linha l andando (fx, fy)? 1 é o
// passo inteiro, e -1 é nunca.
func Cruza(l, x, y, fx, fy)
  var v = MAPA.VERTICES
  var a = LINHAS[l * 7] * 2
  var b = LINHAS[l * 7 + 1] * 2
  var ex = v[b] - v[a]
  var ey = v[b + 1] - v[a + 1]
  var det = fx * ey - fy * ex + 0.0
  ?det = 0
    return -1.0
  var m = ((v[a] - x) * fy - (v[a + 1] - y) * fx) / det
  ?m < 0 | m > 1
    return -1.0
  return ((v[a] - x) * ey - (v[a + 1] - y) * ex) / det

// Usa o que está à frente, a até 80 de distância. Uma parede barra a mão.
func Usa()
  var perto = 1.0
  var qual = -1
  for l = 0 .. LINHAS.Count() / 7 - 1
    var tipo = LINHAS[l * 7 + 3]
    ?LINHAS[l * 7 + 6] < 0 | (tipo ! 0 & tipo ! 2 & tipo ! 88)
      var d = Cruza(l, px, py, math.Cos(ang) * 80, math.Sin(ang) * 80)
      ?d >= 0 & d < perto
        perto = d
        qual = l
  ?qual >= 0
    Aciona(qual)

// Ninguém embaixo da porta que desce.
func Livre(s)
  return SetorDe(px + 16, py + 16) ! s & SetorDe(px - 16, py + 16) ! s & SetorDe(px + 16, py - 16) ! s & SetorDe(px - 16, py - 16) ! s & SetorDe(px, py) ! s

func Moveis()
  for m : movel
    ?m[5] > 0
      var s = m[0]
      var alturas = CHAO
      ?m[1]
        alturas = TETO
      var alvo = m[2]
      ?m[5] = 3
        alvo = m[3]
        ?m[1] & !Livre(s)
          m[5] = 1
          alvo = m[2]
      ?m[5] ! 2
        alturas[s] = alturas[s] + math.Clamp(alvo - alturas[s], -6, 6)
        ?alturas[s] = alvo
          ?m[5] = 3 | !m[4]
            m[5] = 0
          :
            m[5] = 2
            m[6] = 110
      :
        m[6] = m[6] - 1
        ?m[6] <= 0
          m[5] = 3

// ---------------------------------------------------------------- controles

func Botao(x, y)
  return x >= W - 12 & y >= H - 5

func Le()
  fwd = 0.0
  lado = 0.0
  giro = 0.0
  ?keyboard.Down("w") | keyboard.Down("up") | gamepad.Down("up")
    fwd++
  ?keyboard.Down("s") | keyboard.Down("down") | gamepad.Down("down")
    fwd--
  ?keyboard.Down("d")
    lado++
  ?keyboard.Down("a")
    lado--
  ?keyboard.Down("e") | keyboard.Down("right") | gamepad.Down("right")
    giro++
  ?keyboard.Down("q") | keyboard.Down("left") | gamepad.Down("left")
    giro--
  ?math.Abs(gamepad.ly) > 0.2
    fwd = fwd - gamepad.ly
  ?math.Abs(gamepad.lx) > 0.2
    lado = lado + gamepad.lx
  ?math.Abs(gamepad.rx) > 0.15
    giro = giro + gamepad.rx * 1.3
  corre = keyboard.Down("shift") | gamepad.Down("l1")
  abre = keyboard.Down("space") | keyboard.Down("enter") | gamepad.Down("a")
  ?touch.Pressed() & !usouToque
    usouToque = true
    aviso = "Esquerda: andar   Direita: girar"
    avisoT = 150
  for i = 0 .. 9
    ?touch.Down(i)
      var sx = touch.StartX(i)
      var sy = touch.StartY(i)
      ?Botao(sx, sy)
        abre = true
      :?sx < W / 2
        lado = lado + math.Clamp((touch.X(i) - sx) / 8.0, -1, 1)
        fwd = fwd - math.Clamp((touch.Y(i) - sy) / 4.0, -1, 1)
      :
        ?!touch.Pressed(i)
          ang = ang - (touch.X(i) - olharX[i]) * 0.035
        olharX[i] = touch.X(i)
  fwd = math.Clamp(fwd, -1, 1)
  lado = math.Clamp(lado, -1, 1)

?time = 0
  Init()
Le()
?abre & !abriu
  Usa()
abriu = abre
Anda()
Moveis()
Cena()
Mostra()
?avisoT > 0
  avisoT--
  >`1,@H@,#9a8f80,@aviso@
?usouToque
  draw.Box(W - 12, H - 5, 12, 5, #c8a070, 1)
  >`@W - 8@,@H - 3@,#ffe0a0,ABRIR
