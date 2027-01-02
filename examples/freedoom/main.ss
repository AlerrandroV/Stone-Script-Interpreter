// Freedoom: a primeira fase, em braille de duas cores por letra. Ache a chave azul e a saída.
//
// Teclado: WASD ou setas andam, Q e E ou as setas giram, Shift corre, Espaço abre,
//          F ou Ctrl atira, 1 a 4 escolhem a arma, Tab troca
// Controle: alavancas andam e giram, L1 corre, A abre, R2 atira, Y troca a arma
// Toque: a esquerda da tela anda, a direita gira; segure ATIRAR e arraste para mirar
//
// O motor é próprio. O mapa, as texturas e as figuras são do Freedoom: veja LICENCA.txt.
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
// De cada coluna, o que ficou livre atrás de cada parede: as figuras entram ali.
var RECORTE = 24         // no máximo, por coluna
var recortes = []        // quantos
var recorteZ = []        // 1 / distância da parede
var recorteJ = []        // alto * 256 + baixo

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
var vizinhos = []        // de cada setor: [o outro, a linha entre eles]
var visto = []           // de cada setor: o último quadro em que apareceu
// A grade do mapa, em casas de 128: em cada uma, as linhas que passam por ela.
var GRADE = []
var GX = 0
var GY = 0
var GW = 0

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
var atira = false
var troca = 0            // a arma pedida, ou -1 para a próxima
var trocou = false
var olharX = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
var usouToque = false
var aviso = "WASD anda   Q/E gira   F atira   Espaço abre"
var avisoT = 150
var tempo = 0
var modo = 0             // 0 jogando, 1 morto, 2 chegou à saída
var modoT = 0
var vida = 100
var escudo = 0
var balas = 50
var cartuchos = 0
var chave = false
var furia = false        // o punho bate 10 vezes mais forte
var doi = 0              // quadros de borda vermelha
var mortes = 0
var pegos = 0

// ---------------------------------------------------------------- armas

var PUNHO = 1
var PISTOLA = 2
var ESCOPETA = 3
var SERRA = 4
var ARMAS = ["", "PUNHO", "PISTOLA", "ESCOPETA", "SERRA"]
var CADENCIA = [0, 14, 12, 32, 4]
var tenho = []
var arma = 2
var armaT = 0            // quadros até poder atirar de novo
// De cada arma: a figura de cada quadro que falta, do último ao primeiro.
var QUADROS = ["", "AABBCCDDDCCBBB", "AAAACCCBBBBB", "AAAABBBBCCCCCCDDDDDDCCCCBBBBAAAA", "CCDD"]
var MAOS = ["", "PUNG", "PISG", "SHTG", "SAWG"]
var mao = []             // de cada arma: as figuras, na ordem das letras

// ---------------------------------------------------------------- coisas

// Os monstros: soldado, sargento, diabrete e demônio.
var B_TIPO = [3004, 9, 3001, 3002]
var B_NOME = ["POSS", "SPOS", "TROO", "SARG"]
var B_VIDA = [20, 30, 60, 150]
var B_RAIO = [20, 20, 20, 30]
var B_PASSO = [2.3, 3.1, 3.1, 5.0]
var B_DOR = [78, 66, 78, 70]                // a chance, em 100, de parar ao ser ferido
var B_LARGA = [2007, 2001, 0, 0]
var B_ATACA = ["EF", "EF", "EFG", "EFG"]
var B_FERIDO = ["G", "G", "H", "H"]
var B_MORRE = ["HIJKL", "HIJKL", "IJKLM", "IJKLMN"]
var anda = []                               // as figuras de cada um desses quadros
var ataca = []
var ferido = []
var morre = []
var ESTOURA = []
var BOLA = []
var SANGUE = []
var FUMACA = []
// O resto: [tipo, figura, raio de quem barra a passagem, é de pegar?].
var OBJETOS = [[2035, "BAR1A0", 10, false], [2028, "COLUA0", 16, false], [43, "TRE1A0", 16, false], [47, "SMITA0", 16, false],
  [48, "ELECA0", 16, false], [54, "TRE2A0", 32, false], [26, "POL6A0", 16, false], [24, "POL5A0", 0, false],
  [60, "GOR4A0", 0, false], [10, "PLAYW0", 0, false], [12, "PLAYW0", 0, false], [15, "PLAYN0", 0, false],
  [18, "POSSL0", 0, false], [19, "SPOSL0", 0, false], [20, "TROOM0", 0, false], [21, "SARGN0", 0, false],
  [2007, "CLIPA0", 0, true], [2048, "AMMOA0", 0, true], [2008, "SHELA0", 0, true], [2049, "SBOXA0", 0, true],
  [2011, "STIMA0", 0, true], [2012, "MEDIA0", 0, true], [2014, "BON1A0", 0, true], [2015, "BON2A0", 0, true],
  [2018, "ARM1A0", 0, true], [2023, "PSTRA0", 0, true], [2001, "SHOTA0", 0, true], [2005, "CSAWA0", 0, true], [5, "BKEYA0", 0, true]]
var ABERTA = []          // figuras já abertas, ou null

var cn = []              // de cada coisa: o tipo
var cx = []
var cy = []
var cs = []              // o setor
var ca = []              // para onde olha
var cf = []              // a figura, ou -1
var ck = []              // qual monstro é, ou -1
var cv = []              // a vida
var cr = []              // o raio, ou 0 se não barra ninguém
var ce = []              // 0 dorme, 1 persegue, 2 ataca, 3 ferido, 4 morre, 5 acabou
var ct = []              // quadros neste estado
var cp = []              // quadros até escolher outro rumo
var vivos = []           // quem leva tiro: monstros e barris
var solidos = []         // quem barra a passagem
var itens = []
var bolas = []           // de fogo: [x, y, z, vx, vy, vz]
var efeitos = []         // [x, y, z, figuras, quadro]
var figuras = []         // as deste quadro, da mais longe à mais perto
var barrou = -1          // a linha em que o último passo parou
var total = 0
var totalItens = 0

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
    recortes.Add(0)
  for i = 1 .. PW * RECORTE
    recorteZ.Add(0.0)
    recorteJ.Add(0)
  for t : ARTE.PAREDES
    PAREDE.Add(null)
  for t : ARTE.PISOS
    CHAPA.Add(null)
  for f : ARTE.FIGURAS
    ABERTA.Add(null)
  var s = MAPA.SETORES
  for i = 0 .. s.Count() / 7 - 1
    CHAO.Add(s[i * 7])
    TETO.Add(s[i * 7 + 1])
    PISO.Add(s[i * 7 + 2])
    FORRO.Add(s[i * 7 + 3])
    CLARO.Add(s[i * 7 + 4])
    movelDe.Add(-1)
    vizinhos.Add([])
    visto.Add(0)
  InitSegs()
  InitMoveis()
  InitGrade()
  InitFiguras()
  InitSom()
  Comeca()

// A fase do começo.
func Comeca()
  var s = MAPA.SETORES
  for i = 0 .. s.Count() / 7 - 1
    CHAO[i] = s[i * 7]
    TETO[i] = s[i * 7 + 1]
  for m : movel
    m[5] = 0
  for l : [cn, cx, cy, cs, ca, cf, ck, cv, cr, ce, ct, cp, vivos, solidos, itens, bolas, efeitos]
    l.Clear()
  modo = 0
  vida = 100
  escudo = 0
  balas = 50
  cartuchos = 0
  chave = false
  furia = false
  mortes = 0
  pegos = 0
  arma = PISTOLA
  armaT = 0
  tenho = [false, true, true, false, false]
  var c = MAPA.COISAS
  for i = 0 .. c.Count() / 5 - 1
    var k = i * 5
    ?c[k + 3] = 1
      px = c[k] + 0.0
      py = c[k + 1] + 0.0
      ang = math.ToRad(c[k + 2])
    // As da dificuldade média, e não as de quem joga em rede.
    :?c[k + 4] / 2 % 2 = 1 & c[k + 4] / 16 % 2 = 0
      Coisa(c[k + 3], c[k] + 0.0, c[k + 1] + 0.0, math.ToRad(c[k + 2]))
  total = 0
  for i : vivos
    ?ck[i] >= 0
      total++
  totalItens = itens.Count()
  pz = CHAO[SetorDe(px, py)] + 41.0

func InitGrade()
  var v = MAPA.VERTICES
  GX = v[0]
  GY = v[1]
  var mx = GX
  var my = GY
  for i = 0 .. v.Count() / 2 - 1
    GX = math.Min(GX, v[i * 2])
    GY = math.Min(GY, v[i * 2 + 1])
    mx = math.Max(mx, v[i * 2])
    my = math.Max(my, v[i * 2 + 1])
  GX = GX - 128
  GY = GY - 128
  GW = (mx - GX) / 128 + 2
  for i = 1 .. GW * ((my - GY) / 128 + 2)
    GRADE.Add([])
  for l = 0 .. LINHAS.Count() / 7 - 1
    var a = LINHAS[l * 7] * 2
    var b = LINHAS[l * 7 + 1] * 2
    for y = (math.Min(v[a + 1], v[b + 1]) - GY) / 128 .. (math.Max(v[a + 1], v[b + 1]) - GY) / 128
      for x = (math.Min(v[a], v[b]) - GX) / 128 .. (math.Max(v[a], v[b]) - GX) / 128
        GRADE[y * GW + x].Add(l)
    ?LINHAS[l * 7 + 6] >= 0
      a = LADOS[LINHAS[l * 7 + 5] * 6 + 5]
      b = LADOS[LINHAS[l * 7 + 6] * 6 + 5]
      vizinhos[a].Add([b, l])
      vizinhos[b].Add([a, l])

func Fig(nome)
  for i = 0 .. ARTE.FIGURAS.Count() - 1
    ?ARTE.FIGURAS[i][0] = nome
      return i
  return -1

// As figuras de um nome, uma por letra.
func Figs(nome, letras, lado)
  var l = []
  for i = 0 .. string.Size(letras) - 1
    l.Add(Fig(nome + string.Sub(letras, i, 1) + lado))
  return l

func InitFiguras()
  for k = 0 .. 3
    var l = []
    for q = 0 .. 3
      for lado : ["1", "3", "5"]
        l.Add(Fig(B_NOME[k] + string.Sub("ABCD", q, 1) + lado))
    anda.Add(l)
    ataca.Add(Figs(B_NOME[k], B_ATACA[k], "1"))
    ferido.Add(Fig(B_NOME[k] + B_FERIDO[k] + "1"))
    morre.Add(Figs(B_NOME[k], B_MORRE[k], "0"))
  ESTOURA = Figs("BEXP", "ABCDE", "0")
  BOLA = Figs("BAL1", "ABCDE", "0")
  SANGUE = Figs("BLUD", "ABC", "0")
  FUMACA = Figs("PUFF", "ABC", "0")
  mao.Add([])
  for a = 1 .. 4
    mao.Add(Figs(MAOS[a], "ABCD", "0"))
  for o : OBJETOS
    o[1] = Fig(o[1])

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
  visto[f] = tempo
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
      ?t ! alto[x] | b ! baixo[x]
        alto[x] = t
        baixo[x] = b
        ?recortes[x] < RECORTE
          k = x * RECORTE + recortes[x]
          recorteZ[k] = iz
          recorteJ[k] = t * 256 + b
          recortes[x] = recortes[x] + 1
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
    recortes[i] = 0
  abertas = PW
  co = math.Cos(ang)
  se = math.Sin(ang)
  No(NOS.Count() / 14 - 1)
  Figuras()
  ?modo = 0
    Mao()

// ---------------------------------------------------------------- figuras

// Uma figura: [largura, altura, esquerda, topo, cor dos pontos ou -1].
func Abertura(i)
  ?ABERTA[i] = null
    var f = ARTE.FIGURAS[i]
    var p = []
    for y = 6 .. f[2] + 5
      var linha = f[y]
      for x = 0 .. f[1] - 1
        var c = string.Sub(linha, x, 1)
        ?c = "."
          p.Add(-1)
        :
          p.Add(f[5][string.IndexOf(LETRAS, c)])
    ABERTA[i] = [f[1], f[2], f[3], f[4], p]
  return ABERTA[i]

// Guarda uma figura para este quadro, atrás das que estão mais perto.
func Poe(x, y, z, i, vira, luz)
  var dx = x - px
  var dy = y - py
  var fundo = dx * co + dy * se
  var s = dx * se - dy * co
  ?fundo < 14 | math.Abs(s) > fundo + 60
    return
  var n = 0
  for f : figuras
    ?f[0] < fundo
      break
    n++
  figuras.Insert(n, [fundo, s, z, i, vira, luz])

func Figuras()
  figuras.Clear()
  for i = 0 .. cn.Count() - 1
    var f = cf[i]
    ?f >= 0 & visto[cs[i]] = tempo
      var vira = false
      var luz = CLARO[cs[i]] / 16 + 3
      var k = ck[i]
      ?k >= 0
        ?ce[i] < 2
          // De frente, de lado ou de costas.
          var giro = math.FloorToInt((math.Atan2(cy[i] - py, cx[i] - px) - ca[i]) * 4 / math.pi + 4.5) % 8
          var q = 0
          ?ce[i] = 1
            q = (tempo / 5 + i) % 4 * 3
          ?giro > 4
            vira = true
            giro = 8 - giro
          f = anda[k][q + (giro + 1) / 3]
        :?ce[i] = 2
          luz = luz + 4
      ?cn[i] = 60
        Poe(cx[i], cy[i], TETO[cs[i]] - 68, f, false, luz)
      :
        Poe(cx[i], cy[i], CHAO[cs[i]], f, vira, luz)
  for b : bolas
    Poe(b[0], b[1], b[2], BOLA[tempo / 4 % 2], false, 15)
  for e : efeitos
    Poe(e[0], e[1], e[2], e[3][e[4] / 4], false, 15)
  for f : figuras
    Pinta(f[0], f[1], f[2], Abertura(f[3]), f[4], f[5])

func Pinta(fundo, lado, z, f, vira, luz)
  var iz = 1.0 / fundo
  var esc = FOCO * iz * 2          // pontos da tela por ponto da figura
  var w = f[0]
  var h = f[1]
  var p = f[4]
  var s = SOMBRA[math.Clamp(luz - math.FloorToInt(0.006 * fundo), 2, 15)]
  var x0 = PW / 2 + lado * esc / 2 - f[2] * esc
  ?vira
    x0 = PW / 2 + lado * esc / 2 - (w - f[2]) * esc
  var y0 = MEIO - (z - pz) * esc / 2 - f[3] * esc
  var x1 = math.Max(0, math.CeilToInt(x0 - 0.5))
  var x2 = math.Min(PW - 1, math.CeilToInt(x0 + w * esc - 0.5) - 1)
  var y1 = math.Max(0, math.CeilToInt(y0 - 0.5))
  var y2 = math.Min(PH, math.CeilToInt(y0 + h * esc - 0.5))
  ?x1 > x2 | y1 >= y2
    return
  var passo = math.FloorToInt(65536 / esc)
  var v0 = math.FloorToInt((y1 + 0.5 - y0) / esc * 65536)
  for x = x1 .. x2
    // O que a última parede à frente da figura deixou livre.
    var t = y1
    var b = y2
    var n = recortes[x]
    var k = x * RECORTE
    var janela = -1
    ?n > 0
      for i = k .. k + n - 1
        ?recorteZ[i] <= iz
          break
        janela = recorteJ[i]
    ?janela >= 0
      t = math.Max(t, janela / 256)
      b = math.Min(b, janela % 256)
    ?t < b
      var u = math.Min(w - 1, math.FloorToInt((x + 0.5 - x0) / esc))
      ?vira
        u = w - 1 - u
      var c = ONDEX[x]
      var v = v0 + (t - y1) * passo
      for y = t .. b - 1
        k = p[v / 65536 * w + u]
        ?k >= 0
          pontos[ONDEY[y] + c] = s[k]
        v = v + passo

// Um desenho já no tamanho da tela: a arma e o clarão dela.
func Cola(i, dx, dy, luz)
  var f = Abertura(i)
  var w = f[0]
  var p = f[4]
  var s = SOMBRA[luz]
  var x0 = dx - f[2]
  var y0 = dy + 22 - f[3]
  var a = math.Max(0, -x0)
  var b = math.Min(w, PW - x0) - 1
  var ultimo = math.Min(f[1], PH - y0) - 1
  ?a > b | ultimo < 0
    return
  for y = 0 .. ultimo
    var o = ONDEY[y + y0]
    for x = a .. b
      var k = p[y * w + x]
      ?k >= 0
        pontos[o + ONDEX[x + x0]] = s[k]

func Mao()
  var dx = 0
  var dy = 0
  ?armaT = 0 & (fwd ! 0 | lado ! 0)
    dx = math.RoundToInt(math.Sin(tempo * 0.25) * 6)
    dy = math.RoundToInt(math.Abs(math.Cos(tempo * 0.25)) * 4)
  var q = string.IndexOf("ABCD", string.Sub(QUADROS[arma], armaT, 1))
  ?arma = SERRA & armaT = 0
    q = 2 + tempo / 4 % 2
  ?arma = SERRA & atira
    dx = rng % 3
    dy = rng % 3
  ?arma = PISTOLA & armaT > 8
    Cola(Fig("PISFA0"), dx, dy, 15)
  :?arma = ESCOPETA & armaT > 27
    Cola(Fig("SHTFA0"), dx, dy, 15)
  Cola(mao[arma][q], dx, dy, 13)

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

// Cabe alguém em (x, y), com os pés em `pe`? Ele tem 56 de altura e sobe 24.
// `quem` é o monstro, ou -1 para o jogador. Um monstro também não pula de alto.
func Cabe(x, y, pe, raio, quem)
  var v = MAPA.VERTICES
  var s = SetorDe(x, y)
  barrou = -1
  ?CHAO[s] - pe > 24 | TETO[s] - CHAO[s] < 56
    return false
  for gy = math.FloorToInt(y - raio - GY) / 128 .. math.FloorToInt(y + raio - GY) / 128
    for gx = math.FloorToInt(x - raio - GX) / 128 .. math.FloorToInt(x + raio - GX) / 128
      for l : GRADE[gy * GW + gx]
        var k = l * 7
        var a = LINHAS[k] * 2
        var b = LINHAS[k + 1] * 2
        var ax = v[a]
        var ay = v[a + 1]
        var bx = v[b]
        var by = v[b + 1]
        ?math.Min(ax, bx) < x + raio & math.Max(ax, bx) > x - raio & math.Min(ay, by) < y + raio & math.Max(ay, by) > y - raio
          // A caixa toca a linha?
          var dx = bx - ax
          var dy = by - ay
          var longe = math.Abs(dx * (y - ay) - dy * (x - ax))
          ?longe < raio * (math.Abs(dx) + math.Abs(dy))
            ?LINHAS[k + 6] < 0 | LINHAS[k + 2] % 2 = 1 | (quem >= 0 & LINHAS[k + 2] / 2 % 2 = 1)
              return false
            var f = LADOS[LINHAS[k + 5] * 6 + 5]
            var t = LADOS[LINHAS[k + 6] * 6 + 5]
            var fundo = math.Max(CHAO[f], CHAO[t])
            ?fundo - pe > 24 | math.Min(TETO[f], TETO[t]) - math.Max(fundo, pe) < 56
              barrou = l
              return false
            ?quem >= 0 & fundo - math.Min(CHAO[f], CHAO[t]) > 24
              return false
  // Outro corpo no caminho? Quem já está encostado pode se afastar.
  var ox = px
  var oy = py
  ?quem >= 0
    ox = cx[quem]
    oy = cy[quem]
    var d = math.Max(math.Abs(x - px), math.Abs(y - py))
    ?d < raio + 16 & d < math.Max(math.Abs(ox - px), math.Abs(oy - py))
      return false
  for i : solidos
    ?i ! quem
      var longe = math.Max(math.Abs(x - cx[i]), math.Abs(y - cy[i]))
      ?longe < raio + cr[i] & longe < math.Max(math.Abs(ox - cx[i]), math.Abs(oy - cy[i]))
        return false
  return true

// Em que parte do caminho reto de um ponto a outro há uma parede? 2 é livre.
func Raio(x, y, z, fx, fy, fz)
  var dx = fx - x
  var dy = fy - y
  var n = math.FloorToInt(math.Max(math.Abs(dx), math.Abs(dy)) / 40) + 1
  var perto = 2.0
  var antes = -1
  for i = 0 .. n
    ?perto * n < i - 1
      return perto
    var g = math.FloorToInt(y + dy * i / n - GY) / 128 * GW + math.FloorToInt(x + dx * i / n - GX) / 128
    ?g ! antes
      antes = g
      ?g >= 0 & g < GRADE.Count()
        for l : GRADE[g]
          var d = Cruza(l, x, y, dx, dy)
          ?d >= 0 & d < perto & d <= 1
            ?LINHAS[l * 7 + 6] < 0
              perto = d
            :
              var h = z + (fz - z) * d
              var a = LADOS[LINHAS[l * 7 + 5] * 6 + 5]
              var b = LADOS[LINHAS[l * 7 + 6] * 6 + 5]
              ?h < math.Max(CHAO[a], CHAO[b]) | h > math.Min(TETO[a], TETO[b])
                perto = d
  return perto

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
    ?Cabe(px + dx, py + dy, pz - 41, 16, -1)
      px = px + dx
      py = py + dy
    :?Cabe(px + dx, py, pz - 41, 16, -1)
      px = px + dx
    :?Cabe(px, py + dy, pz - 41, 16, -1)
      py = py + dy
    for l : aoPassar
      var d = Cruza(l, x0, y0, px - x0, py - y0)
      ?d >= 0 & d <= 1
        Aciona(l)
  var s = SetorDe(px, py)
  // O setor 7 queima quem pisa nele.
  ?MAPA.SETORES[s * 7 + 5] = 7 & pz <= CHAO[s] + 41 & tempo % 32 = 0
    Apanha(5)
  var alvo = CHAO[s] + 41.0
  // Sobe aos poucos, e cai mais depressa.
  ?pz < alvo
    pz = math.Min(alvo, pz + 8)
  :?pz > alvo
    pz = math.Max(alvo, pz - 14)

func Aciona(l)
  ?LINHAS[l * 7 + 3] = 11
    Muda(2)
    Toca(S_FIM, 0.5)
  ?LINHAS[l * 7 + 3] = 26 & !chave
    Avisa("Esta porta pede a chave azul")
    Toca(S_VAZIO, 0.5)
    return
  ?move[l] ! null
    for m : move[l]
      ?movel[m][5] ! 1
        movel[m][5] = 1
        Toca(S_PORTA, 0.35)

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
  for i : vivos
    ?cs[i] = s & ce[i] < 4
      return false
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

// ---------------------------------------------------------------- monstros e itens

func Coisa(tipo, x, y, a)
  var k = B_TIPO.IndexOf(tipo)
  var i = cn.Count()
  var f = -1
  var raio = 0
  var v = 0
  ?k >= 0
    f = anda[k][0]
    raio = B_RAIO[k]
    v = B_VIDA[k]
    vivos.Add(i)
  :
    for o : OBJETOS
      ?o[0] = tipo
        f = o[1]
        raio = o[2]
        ?o[3]
          itens.Add(i)
    ?tipo = 2035
      v = 20
      vivos.Add(i)
  ?f < 0
    return
  ?raio > 0
    solidos.Add(i)
  cn.Add(tipo)
  cx.Add(x)
  cy.Add(y)
  cs.Add(SetorDe(x, y))
  ca.Add(a)
  cf.Add(f)
  ck.Add(k)
  cv.Add(v)
  cr.Add(raio)
  ce.Add(0)
  ct.Add(0)
  cp.Add(0)

func Estado(i, e)
  ce[i] = e
  ct[i] = 0

func Ve(i)
  return Raio(px, py, pz, cx[i], cy[i], CHAO[cs[i]] + 40) > 1

func Acorda(i)
  ?ce[i] = 0 & ck[i] >= 0
    Estado(i, 1)
    TocaEm(S_ACORDA[ck[i]], 0.5, cx[i], cy[i])

// O tiro se ouve pelos setores abertos: uma porta fechada segura o som.
func Barulho()
  var s = SetorDe(px, py)
  var ouve = [s]
  var ja = []
  for c : CHAO
    ja.Add(false)
  ja[s] = true
  for n = 0 .. CHAO.Count() - 1
    ?n >= ouve.Count()
      break
    s = ouve[n]
    for v : vizinhos[s]
      ?!ja[v[0]] & math.Min(TETO[s], TETO[v[0]]) > math.Max(CHAO[s], CHAO[v[0]]) & LINHAS[v[1] * 7 + 2] / 64 % 2 = 0
        ja[v[0]] = true
        ouve.Add(v[0])
  for i : vivos
    ?ja[cs[i]] & math.Abs(cx[i] - px) + math.Abs(cy[i] - py) < 1600
      Acorda(i)

func Bichos()
  for i : vivos
    var k = ck[i]
    var e = ce[i]
    ct[i] = ct[i] + 1
    ?e = 0
      // Dormindo, vê quem passa à frente dele.
      ?k >= 0 & (tempo + i) % 8 = 0 & modo = 0
        var dx = px - cx[i]
        var dy = py - cy[i]
        ?dx * dx + dy * dy < 2000000 & dx * math.Cos(ca[i]) + dy * math.Sin(ca[i]) > 0
          ?Ve(i)
            Acorda(i)
    :?e = 1
      Persegue(i, k)
    :?e = 2
      Ataque(i, k)
    :?e = 3
      cf[i] = ferido[k]
      ?ct[i] > 8
        Estado(i, 1)
        ct[i] = 20
    :?e = 4
      var l = ESTOURA
      ?k >= 0
        l = morre[k]
      :?ct[i] = 8
        Estouro(cx[i], cy[i], CHAO[cs[i]] + 20)
      cf[i] = l[math.Min(ct[i] / 5, l.Count() - 1)]
      ?ct[i] >= l.Count() * 5
        ce[i] = 5
        ?k < 0
          cf[i] = -1
  // Quem acabou de morrer sai da lista dos que levam tiro.
  ?vivos.Count() > 0
    for n = vivos.Count() - 1 .. 0
      ?ce[vivos[n]] = 5
        vivos.RemoveAt(n)

func Persegue(i, k)
  var dx = px - cx[i]
  var dy = py - cy[i]
  var longe = math.Sqrt(dx * dx + dy * dy)
  ?modo = 0 & ct[i] > 20 & (tempo + i) % 8 = 0
    ?k > 1 & longe < 68
      ?Ve(i)
        Estado(i, 2)
        return
    :?k < 3 & rng % 100 < math.Clamp(38 - longe / 45, 5, 32)
      ?Ve(i)
        Estado(i, 2)
        return
  cp[i] = cp[i] - 1
  ?cp[i] <= 0
    Rumo(i, k, math.Atan2(dy, dx))
  var x = cx[i] + math.Cos(ca[i]) * B_PASSO[k]
  var y = cy[i] + math.Sin(ca[i]) * B_PASSO[k]
  ?Cabe(x, y, CHAO[cs[i]], B_RAIO[k], i)
    cx[i] = x
    cy[i] = y
    cs[i] = SetorDe(x, y)
  :?barrou >= 0
    // Ele também abre portas.
    ?LINHAS[barrou * 7 + 3] = 1
      Aciona(barrou)
    :
      cp[i] = 0
  :
    cp[i] = 0

// Vai direto ao jogador, em passos de 45 graus; se não der, tenta os lados.
func Rumo(i, k, alvo)
  var q = math.pi / 4
  var lado = q
  ?rng % 2 = 0
    lado = -q
  alvo = math.Round(alvo / q) * q
  for d : [0, 1, -1, 2, -2, 3, -3, 4]
    var a = alvo + lado * d
    ?Cabe(cx[i] + math.Cos(a) * B_PASSO[k] * 2, cy[i] + math.Sin(a) * B_PASSO[k] * 2, CHAO[cs[i]], B_RAIO[k], i)
      ca[i] = a
      cp[i] = 8 + rng % 12
      return
    ?barrou >= 0
      ?LINHAS[barrou * 7 + 3] = 1
        ca[i] = a
        cp[i] = 20
        return
  cp[i] = 15

func Ataque(i, k)
  var l = ataca[k]
  var n = l.Count()
  var dx = px - cx[i]
  var dy = py - cy[i]
  var longe = math.Sqrt(dx * dx + dy * dy)
  ca[i] = math.Atan2(dy, dx)
  cf[i] = l[math.Min(ct[i] * n / 24, n - 1)]
  ?ct[i] = 24 - 24 / n & modo = 0
    TocaEm(S_ATAQUE[k], 0.5, cx[i], cy[i])
    ?k > 1 & longe < 72
      Apanha((rng % 8 + 1) * 3)
    :?k = 2
      var z = CHAO[cs[i]] + 32
      var t = math.Max(longe / 11.0, 1)
      bolas.Add([cx[i], cy[i], z, dx / t, dy / t, (pz - 9 - z) / t])
    :?k < 2
      for b = 0 .. k * 2
        // Mira torta: de longe, muitos erram.
        ?math.Abs((rngf - rngf) * 0.3 * longe) < 18 & Ve(i)
          Apanha((rng % 5 + 1) * 3)
  ?ct[i] >= 24
    Estado(i, 1)

func Bolas()
  ?bolas.Count() > 0
    for n = bolas.Count() - 1 .. 0
      var b = bolas[n]
      var x = b[0] + b[3]
      var y = b[1] + b[4]
      var z = b[2] + b[5]
      var acaba = Raio(b[0], b[1], b[2], x, y, z) <= 1
      ?!acaba & math.Abs(x - px) < 22 & math.Abs(y - py) < 22 & math.Abs(z - pz + 15) < 45
        Apanha((rng % 8 + 1) * 3)
        acaba = true
      ?acaba
        efeitos.Add([b[0], b[1], b[2], [BOLA[2], BOLA[3], BOLA[4]], 0])
        bolas.RemoveAt(n)
      :
        b[0] = x
        b[1] = y
        b[2] = z
  ?efeitos.Count() > 0
    for n = efeitos.Count() - 1 .. 0
      var e = efeitos[n]
      e[4] = e[4] + 1
      ?e[4] >= e[3].Count() * 4
        efeitos.RemoveAt(n)

// A explosão fere todos em volta, também o jogador e os outros barris.
func Estouro(x, y, z)
  TocaEm(S_ESTOURO, 0.9, x, y)
  for i : vivos
    var d = 128 - math.Max(math.Max(math.Abs(cx[i] - x), math.Abs(cy[i] - y)) - cr[i], 0)
    ?d > 0 & ce[i] < 4
      ?Raio(x, y, z, cx[i], cy[i], CHAO[cs[i]] + 30) > 1
        Fere(i, math.FloorToInt(d))
  var d = 128 - math.Max(math.Max(math.Abs(px - x), math.Abs(py - y)) - 16, 0)
  ?d > 0
    ?Raio(x, y, z, px, py, pz) > 1
      Apanha(math.FloorToInt(d))

func Fere(i, dano)
  var k = ck[i]
  cv[i] = cv[i] - dano
  ?cv[i] <= 0
    Estado(i, 4)
    solidos.RemoveAt(solidos.IndexOf(i))
    ?k >= 0
      mortes++
      TocaEm(S_MORTE[k], 0.6, cx[i], cy[i])
      ?B_LARGA[k] > 0
        Coisa(B_LARGA[k], cx[i], cy[i], 0.0)
  :?k >= 0
    Acorda(i)
    ?rng % 100 < B_DOR[k]
      Estado(i, 3)

func Apanha(dano)
  ?modo ! 0
    return
  var segura = math.Min(escudo, dano / 3)
  escudo = escudo - segura
  vida = vida - dano + segura
  doi = 6
  ?vida <= 0
    vida = 0
    Muda(1)
    Toca(S_FIM, 0.6)
  :
    Toca(S_DOR, 0.6)

func Muda(m)
  modo = m
  modoT = 0

func Avisa(texto)
  aviso = texto
  avisoT = 90

// Pega o item? Devolve o que dizer, ou "" se ele não serve agora.
func Pega(tipo)
  ?tipo = 2007 | tipo = 2048
    ?balas >= 200
      return ""
    ?tipo = 2007
      balas = math.Min(200, balas + 10)
      return "Um pente de balas"
    balas = math.Min(200, balas + 50)
    return "Uma caixa de balas"
  :?tipo = 2008 | tipo = 2049
    ?cartuchos >= 50
      return ""
    ?tipo = 2008
      cartuchos = math.Min(50, cartuchos + 4)
      return "4 cartuchos"
    cartuchos = math.Min(50, cartuchos + 20)
    return "Uma caixa de cartuchos"
  :?tipo = 2011 | tipo = 2012
    ?vida >= 100
      return ""
    ?tipo = 2011
      vida = math.Min(100, vida + 10)
      return "Um curativo"
    vida = math.Min(100, vida + 25)
    return "Um kit médico"
  :?tipo = 2014
    vida = math.Min(200, vida + 1)
    return "Vida +1"
  :?tipo = 2015
    escudo = math.Min(200, escudo + 1)
    return "Escudo +1"
  :?tipo = 2018
    ?escudo >= 100
      return ""
    escudo = 100
    return "Um colete"
  :?tipo = 2023
    vida = math.Max(100, vida)
    furia = true
    return "Fúria! O punho bate 10 vezes mais forte"
  :?tipo = 5
    chave = true
    return "A chave azul!"
  var qual = ESCOPETA
  ?tipo = 2005
    qual = SERRA
  ?qual = ESCOPETA
    ?tenho[qual] & cartuchos >= 50
      return ""
    cartuchos = math.Min(50, cartuchos + 8)
  ?!tenho[qual]
    tenho[qual] = true
    arma = qual
    armaT = 0
  ?qual = SERRA
    return "Uma motosserra! Ache carne."
  return "Uma escopeta!"

func Itens()
  ?itens.Count() = 0
    return
  for n = itens.Count() - 1 .. 0
    var i = itens[n]
    ?math.Abs(cx[i] - px) < 36 & math.Abs(cy[i] - py) < 36 & math.Abs(CHAO[cs[i]] - pz + 41) < 48
      var texto = Pega(cn[i])
      ?string.Size(texto) > 0         // para textos, `!` é "não contém"
        pegos++
        Avisa(texto)
        cf[i] = -1
        itens.RemoveAt(n)
        ?cn[i] = 5 | cn[i] = 2001 | cn[i] = 2005 | cn[i] = 2023
          Toca(S_ACHOU, 0.5)
        :
          Toca(S_ITEM, 0.4)

// ---------------------------------------------------------------- tiro

func Municao(a)
  ?a = PISTOLA
    return balas
  ?a = ESCOPETA
    return cartuchos
  return 1

func Arma()
  ?armaT > 0
    armaT--
    return
  ?troca ! 0
    var a = troca
    ?a < 0
      a = arma % 4 + 1
      for i = 1 .. 3
        ?!tenho[a]
          a = a % 4 + 1
    ?tenho[a] & a ! arma
      arma = a
      Toca(S_VAZIO, 0.3)
  ?!atira
    return
  ?Municao(arma) = 0
    // Acabou: vai para a melhor que ainda atira.
    Toca(S_VAZIO, 0.5)
    arma = PUNHO
    ?balas > 0
      arma = PISTOLA
    :?tenho[SERRA]
      arma = SERRA
    :?cartuchos > 0 & tenho[ESCOPETA]
      arma = ESCOPETA
    armaT = 8
    return
  armaT = CADENCIA[arma] - 1
  ?arma = PISTOLA
    balas--
    Toca(S_PISTOLA, 0.5)
    Tiro(ang, (rng % 3 + 1) * 5, 2048)
  :?arma = ESCOPETA
    cartuchos--
    Toca(S_ESCOPETA, 0.8)
    for i = 1 .. 7
      Tiro(ang + (rngf - rngf) * 0.1, (rng % 3 + 1) * 5, 2048)
  :?arma = SERRA
    Toca(S_SERRA, 0.3)
    Tiro(ang, (rng % 10 + 1) * 2, 70)
  :
    var forte = 2
    ?furia
      forte = 20
    Tiro(ang, (rng % 10 + 1) * forte, 70)
  Barulho()

// Acerta o primeiro que estiver na linha. A mira vertical é sozinha, e quem
// está longe tem uma folga, porque a tela tem poucos pontos.
func Tiro(a, dano, alcance)
  var c = math.Cos(a)
  var s = math.Sin(a)
  var perto = alcance + 0.0
  var qual = -1
  for i : vivos
    ?ce[i] < 4
      var dx = cx[i] - px
      var dy = cy[i] - py
      var d = dx * c + dy * s
      ?d > 0 & d - cr[i] < perto & math.Abs(dx * s - dy * c) < cr[i] + d * 0.02
        ?Raio(px, py, pz, cx[i], cy[i], CHAO[cs[i]] + 30) > 1
          perto = d
          qual = i
  ?qual >= 0
    ?ck[qual] >= 0
      efeitos.Add([px + c * (perto - 18), py + s * (perto - 18), CHAO[cs[qual]] + 30 + rng % 12, SANGUE, 0])
      ?alcance < 100
        Toca(S_SOCO, 0.6)
    Fere(qual, dano)
  :
    var f = Raio(px, py, pz, px + c * alcance, py + s * alcance, pz)
    ?f <= 1
      var d = f * alcance - 6
      efeitos.Add([px + c * d, py + s * d, pz - 4 + rng % 8, FUMACA, 0])

// ---------------------------------------------------------------- som

var S_PISTOLA = null
var S_ESCOPETA = null
var S_SERRA = null
var S_SOCO = null
var S_VAZIO = null
var S_PORTA = null
var S_ESTOURO = null
var S_DOR = null
var S_ITEM = null
var S_ACHOU = null
var S_FIM = null
var S_ACORDA = []        // de cada monstro, como os dois seguintes
var S_ATAQUE = []
var S_MORTE = []

func InitSom()
  audio.AddSynth("baque", "noise", 0, 0.12, 0, 0.04)
  audio.AddSynth("estrondo", "noise", 0, 0.6, 0, 0.15)
  audio.AddSynth("rosnado", "saw", 0.03, 0.25, 0.4, 0.15)
  S_PISTOLA = audio.Mix([[audio.Note("A4", 0.12, "baque"), 0], [audio.Frequencies([900, 420, 180], 0.02, "saw"), 0]])
  S_ESCOPETA = audio.Mix([[audio.Note("C3", 0.45, "estrondo"), 0], [audio.Note("C5", 0.05, "baque"), 0.5], [audio.Note("E5", 0.05, "baque"), 0.68]])
  S_SERRA = audio.Frequencies([95, 120, 90, 130], 0.035, "saw")
  S_SOCO = audio.Note("A2", 0.1, "baque")
  S_VAZIO = audio.Frequencies([240, 0, 160], 0.02)
  S_PORTA = audio.Frequencies([70, 78, 88, 96, 104, 110, 104, 90], 0.07, "saw")
  S_ESTOURO = audio.Note("C2", 0.9, "estrondo")
  S_DOR = audio.Frequencies([230, 190, 150, 115], 0.045, "saw")
  S_ITEM = audio.Notes(["G4", "D5"], 0.06, "chip")
  S_ACHOU = audio.Notes(["C4", "E4", "G4", "C5"], 0.07, "chip")
  S_FIM = audio.Notes([["A2", "C3", "E3"], ["E2", "G2", "B2"]], 0.5, "lead")
  S_ACORDA = [audio.Notes(["E3", "G3", "C3"], 0.09, "rosnado"), audio.Notes(["C3", "E3", "A2"], 0.1, "rosnado"),
    audio.Notes(["A3", "D#4", "G3", "E3"], 0.08, "rosnado"), audio.Notes([["C2", "F#2"], ["A#1", "F2"]], 0.2, "rosnado")]
  S_ATAQUE = [S_PISTOLA, S_ESCOPETA, audio.Frequencies([300, 420, 560, 480, 360], 0.04, "noise"), audio.Notes(["G2", "C2"], 0.1, "rosnado")]
  S_MORTE = [audio.Frequencies([330, 280, 220, 170, 120, 85], 0.05, "saw"), audio.Frequencies([280, 230, 190, 140, 100, 70], 0.06, "saw"),
    audio.Frequencies([500, 380, 460, 300, 200, 120, 70], 0.06, "saw"), audio.Frequencies([160, 120, 140, 90, 70, 50], 0.1, "saw")]

func Toca(som, volume)
  som.pan = 0
  som.volume = volume
  som.Play()

// Um som no mapa: mais baixo longe e do lado de onde vem.
func TocaEm(som, volume, x, y)
  var dx = x - px
  var dy = y - py
  var d = math.Sqrt(dx * dx + dy * dy) + 1
  som.pan = math.Clamp((dx * se - dy * co) / d, -1, 1) * 0.8
  som.volume = volume * math.Clamp(1.1 - d / 1600, 0.08, 1)
  som.Play()

// ---------------------------------------------------------------- controles

// Os botões do toque: [x, y, largura, altura, nome].
var B_ATIRA = [W - 18, H - 9, 18, 9, "ATIRAR"]
var B_ABRE = [W - 18, H - 15, 18, 5, "ABRIR"]
var B_ARMA = [W - 18, H - 21, 18, 5, "ARMA"]

func NoBotao(b, x, y)
  return x >= b[0] & y >= b[1] & x < b[0] + b[2] & y < b[1] + b[3]

func Botao(b)
  var meio = string.Sub("────────────────────", 0, b[2] - 2)
  >`@b[0]@,@b[1]@,#ffe0a0,╭@meio@╮
  >`@b[0]@,@b[1] + b[3] - 1@,#ffe0a0,╰@meio@╯
  for y = b[1] + 1 .. b[1] + b[3] - 2
    >`@b[0]@,@y@,#ffe0a0,│
    >`@b[0] + b[2] - 1@,@y@,#ffe0a0,│
  var n = string.Size(b[4]) + 2
  var x = b[0] + (b[2] - n) / 2
  draw.Bg(x, b[1] + b[3] / 2, #202020, n, 1)
  >`@x@,@b[1] + b[3] / 2@,#ffe0a0, @b[4]@ 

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
  atira = keyboard.Down("f") | keyboard.Down("ctrl") | gamepad.Down("r2")
  var pede = 0
  ?keyboard.Down("tab") | gamepad.Down("y")
    pede = -1
  for i = 1 .. 4
    ?keyboard.Down("" + i)
      pede = i
  ?touch.Pressed() & !usouToque
    usouToque = true
    aviso = "Esquerda anda   Direita gira   Segure ATIRAR e arraste para mirar"
    avisoT = 150
  for i = 0 .. 9
    ?touch.Down(i)
      var sx = touch.StartX(i)
      var sy = touch.StartY(i)
      ?NoBotao(B_ABRE, sx, sy)
        abre = true
      :?NoBotao(B_ARMA, sx, sy)
        pede = -1
      :?sx < W / 2
        lado = lado + math.Clamp((touch.X(i) - sx) / 8.0, -1, 1)
        fwd = fwd - math.Clamp((touch.Y(i) - sy) / 4.0, -1, 1)
      :
        // O dedo que atira também mira, e mais fino.
        var fino = 0.035
        ?NoBotao(B_ATIRA, sx, sy)
          atira = true
          fino = 0.022
        ?!touch.Pressed(i)
          ang = ang - (touch.X(i) - olharX[i]) * fino
        olharX[i] = touch.X(i)
  fwd = math.Clamp(fwd, -1, 1)
  lado = math.Clamp(lado, -1, 1)
  troca = 0
  ?!trocou
    troca = pede
  trocou = pede ! 0

// ---------------------------------------------------------------- painel

func Painel()
  ?doi > 0
    doi--
    draw.Bg(0, 0, #b01010, W, 1)
    draw.Bg(0, 0, #b01010, 2, H)
    draw.Bg(W - 2, 0, #b01010, 2, H)
  var cor = "#70e070"
  ?vida < 30
    cor = "#ff5040"
  :?vida < 60
    cor = "#ffc040"
  >`1,@H@,@cor@,VIDA @vida@
  >`11,@H@,#70b0ff,ESCUDO @escudo@
  ?arma = PISTOLA | arma = ESCOPETA
    >`23,@H@,#ffe0a0,@ARMAS[arma]@ @Municao(arma)@
  :
    >`23,@H@,#ffe0a0,@ARMAS[arma]@
  ?chave
    >`37,@H@,#6080ff,CHAVE
  ?avisoT > 0
    avisoT--
    >`46,@H@,#d0c8b8,@aviso@
  ?usouToque
    Botao(B_ATIRA)
    Botao(B_ABRE)
    Botao(B_ARMA)

func Quadro(linhas, cor)
  var w = 46
  var x = (W - w) / 2
  var y = 12
  draw.Bg(x, y - 1, #101010, w, linhas.Count() + 2)
  var vazio = "                                              "
  for i = -1 .. linhas.Count()
    >`@x@,@y + i@,@cor@,@vazio@
  for l : linhas
    >`@(W - string.Size(l)) / 2@,@y@,@cor@,@l@
    y++

?time = 0
  Init()
tempo++
Le()
?modo = 0
  ?abre & !abriu
    Usa()
  Arma()
  Anda()
  Itens()
:
  modoT++
  ?modo = 1
    pz = math.Max(CHAO[SetorDe(px, py)] + 12, pz - 2)
  ?modoT > 20 & abre & !abriu
    Comeca()
abriu = abre
Moveis()
Bichos()
Bolas()
Cena()
Mostra()
Painel()
?modo = 1
  Quadro(["VOCÊ MORREU", "", "Abra para tentar de novo"], "#ff6050")
:?modo = 2
  Quadro(["Você chegou ao fim da E1M1!", "", "Monstros: " + mortes + " de " + total, "Itens: " + pegos + " de " + totalItens, "", "Abra para jogar de novo"], "#ffe0a0")
