// Freedoom: a primeira fase, em quadrados de cor cheia. Ache a chave azul e a saída.
//
// Teclado: WASD ou setas andam, Q e E ou as setas giram, Shift corre, Espaço abre,
//          F ou Ctrl atira, 1 a 4 escolhem a arma, Tab troca,
//          V muda o fundo: braille, letras ou cor lisa
// Controle: alavancas andam e giram, L1 corre, A abre, R2 atira, Y troca a arma, X o fundo
// Toque: a esquerda da tela anda, a direita gira; segure ATIRAR e arraste para mirar
//
// O motor e as figuras são próprios. O mapa e a cor das paredes são do Freedoom:
// veja LICENCA.txt. A tela é desenhada da frente para trás, pela árvore BSP do
// mapa: cada coluna guarda o que ainda está livre entre o alto e o baixo. Como na
// Cripta, cada letra é um quadrado de uma cor só, e a parede escurece com a
// distância e leva as juntas dos blocos. Por cima dos fundos, um braille ou uma
// letra ao acaso.
config.title = "Freedoom"
config.width = 120
config.height = 36
config.fps = 30
config.border = false
config.background = "#000000"

var MAPA = import mapa
var ARTE = import arte
var FIG = import figuras

// ---------------------------------------------------------------- tela

var W = 120              // letras
var H = 34               // linhas da vista; as outras duas são o painel
var MEIO = 17            // a linha do horizonte
var FOCO = 60.0          // 90 graus de visão
var FV = 30.0            // o mesmo na vertical: uma letra tem o dobro de altura
var PERTO = 4.0

var TINTA = []           // as 32768 cores da tela, como texto
// De cada luz, de 0 a 15: a cor de cada parede, a da junta dela, a de cada piso e
// a de cada letra das figuras. São números: a posição em TINTA.
var PINTA = []
var JUNTA = []
var PLANO = []
var TOM = []
var CEU = []             // de cada linha
// De cada parede: a largura e a altura dos blocos, e o quanto cada fileira anda.
var BLOCO = []
var tela = []            // a cor de cada letra da vista
// As letras dos fundos: presas ao mapa, para andarem com ele, e de um tom só um
// pouco diferente do fundo. "#" deixa a casa vazia.
var ESTILOS = ["", "⠁⠂⠃⠄⠅⠆⠇⠈⠉⠊⠋⠌⠍⠎⠏⠐⠑⠒⠓⠔⠕⠖⠗⠘⠙⠚⠛⠜⠝⠞⠟⠠⠡⠢⠣⠤⠥⠦⠧⠨⠩⠪⠫⠬⠭⠮⠯⠰⠱⠲⠳⠴⠵⠶⠷⠸⠹⠺⠻⠼⠽⠾⠿⡀⡁⡂⡃⡄⡅⡆⡇⡈⡉⡊⡋⡌⡍⡎⡏⡐⡑⡒⡓⡔⡕⡖⡗⡘⡙⡚⡛⡜⡝⡞⡟⡠⡡⡢⡣⡤⡥⡦⡧⡨⡩⡪⡫⡬⡭⡮⡯⡰⡱⡲⡳⡴⡵⡶⡷⡸⡹⡺⡻⡼⡽⡾⡿⢀⢁⢂⢃⢄⢅⢆⢇⢈⢉⢊⢋⢌⢍⢎⢏⢐⢑⢒⢓⢔⢕⢖⢗⢘⢙⢚⢛⢜⢝⢞⢟⢠⢡⢢⢣⢤⢥⢦⢧⢨⢩⢪⢫⢬⢭⢮⢯⢰⢱⢲⢳⢴⢵⢶⢷⢸⢹⢺⢻⢼⢽⢾⢿⣀⣁⣂⣃⣄⣅⣆⣇⣈⣉⣊⣋⣌⣍⣎⣏⣐⣑⣒⣓⣔⣕⣖⣗⣘⣙⣚⣛⣜⣝⣞⣟⣠⣡⣢⣣⣤⣥⣦⣧⣨⣩⣪⣫⣬⣭⣮⣯⣰⣱⣲⣳⣴⣵⣶⣷⣸⣹⣺⣻⣼⣽⣾⣿", "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz+-*/=<>?!&%$@[]{}()~^:;"]
var NOMES = ["cor lisa", "braille", "letras"]
var estilo = 1
var SORTE = []           // de cada estilo, 4096 letras sorteadas
var LETRA = []           // de cada cor de fundo, a da letra
var GRAO = []            // de cada distância, o lado da casa de uma letra no mapa
var sinal = []           // de cada letra da vista: a posição em SORTE, ou -1
var alto = []            // de cada coluna: a primeira linha livre
var baixo = []           // e a primeira que já não é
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
var MAOS = [null, FIG.M_PUNHO, FIG.M_PISTOLA, FIG.M_ESCOPETA, FIG.M_SERRA]

// ---------------------------------------------------------------- coisas

// Os monstros: soldado, sargento, diabrete e demônio.
var B_TIPO = [3004, 9, 3001, 3002]
var B_FIG = [FIG.SOLDADO, FIG.SARGENTO, FIG.DIABRETE, FIG.DEMONIO]
var B_VIDA = [20, 30, 60, 150]
var B_RAIO = [20, 20, 20, 30]
var B_PASSO = [2.3, 3.1, 3.1, 5.0]
var B_DOR = [78, 66, 78, 70]                // a chance, em 100, de parar ao ser ferido
var B_LARGA = [2007, 2001, 0, 0]
var B_MIRA = [12, 12, 16, 16]               // em que quadro do ataque ele acerta
// O resto: [tipo, figura, raio de quem barra a passagem, é de pegar?].
var OBJETOS = [[2035, FIG.BARRIL, 10, false], [2028, FIG.LUMINARIA, 16, false], [43, FIG.TRONCO, 16, false], [47, FIG.ARBUSTO, 16, false],
  [48, FIG.POSTE, 16, false], [54, FIG.ARVORE, 32, false], [26, FIG.EMPALADO, 16, false], [24, FIG.RESTOS, 0, false],
  [60, FIG.PENDURADO, 0, false], [10, FIG.RESTOS, 0, false], [12, FIG.RESTOS, 0, false], [15, FIG.CORPO, 0, false],
  [18, FIG.SOLDADO[3], 0, false], [19, FIG.SARGENTO[3], 0, false], [20, FIG.DIABRETE[3], 0, false], [21, FIG.DEMONIO[3], 0, false],
  [2007, FIG.PENTE, 0, true], [2048, FIG.BALAS, 0, true], [2008, FIG.CARTUCHOS, 0, true], [2049, FIG.CAIXA, 0, true],
  [2011, FIG.CURATIVO, 0, true], [2012, FIG.KIT, 0, true], [2014, FIG.FRASCO, 0, true], [2015, FIG.ELMO, 0, true],
  [2018, FIG.COLETE, 0, true], [2023, FIG.FURIA, 0, true], [2001, FIG.ESCOPETA, 0, true], [2005, FIG.SERRA, 0, true], [5, FIG.CHAVE, 0, true]]

var cn = []              // de cada coisa: o tipo
var cx = []
var cy = []
var cs = []              // o setor
var ca = []              // para onde olha
var cf = []              // a figura, ou null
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
  InitCores()
  for i = 1 .. W * H
    tela.Add(0)
    sinal.Add(-1)
  for i = 1 .. W
    alto.Add(0)
    baixo.Add(0)
    recortes.Add(0)
  for i = 1 .. W * RECORTE
    recorteZ.Add(0.0)
    recorteJ.Add(0)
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

// A cor c, um número de 0 a 255 por parte, com a luz k.
func Tinta(c, k)
  return math.Clamp(math.RoundToInt(c[0] * k / 8.2), 0, 31) * 1024 + math.Clamp(math.RoundToInt(c[1] * k / 8.2), 0, 31) * 32 + math.Clamp(math.RoundToInt(c[2] * k / 8.2), 0, 31)

func InitCores()
  for i = 0 .. 32767
    var v = i / 1024 * 33 / 4
    var d = i / 32 % 32 * 33 / 4
    var a = i % 32 * 33 / 4
    TINTA.Add(color.FromRGB(v, d, a))
    ?v + d + a > 540
      LETRA.Add(color.FromRGB(v * 3 / 4, d * 3 / 4, a * 3 / 4))
    :
      LETRA.Add(color.FromRGB(v * 3 / 2 + 18, d * 3 / 2 + 18, a * 3 / 2 + 18))
  for e : ESTILOS
    var l = []
    ?string.Size(e) > 0
      for i = 0 .. 4095
        ?rng < 6000
          l.Add(string.Sub(e, rng * string.Size(e) / 10000, 1))
        :
          l.Add("#")
    SORTE.Add(l)
  var g = 1
  for i = 0 .. 4095
    ?i > g * 60
      g = g * 2
    GRAO.Add(g)
  // Cinza com cinza se confunde: o metal puxa para o azul, e o concreto, para o bege.
  var paredes = []
  for p : ARTE.PAREDES
    var c = color.ToRGB(p[0])
    ?p[1] = "metal"
      c = [c[0] * 0.85, c[1], c[2] * 1.25 + 8]
      BLOCO.Add([64, 128, 0])
    :?p[1] = "tijolo"
      c = [c[0] * 1.1, c[1], c[2] * 0.9]
      BLOCO.Add([64, 32, 32])
    :?p[1] = "bloco"
      c = [c[0], c[1] * 0.95, c[2] * 0.85]
      BLOCO.Add([64, 64, 32])
    :?p[1] = "porta"
      c = [c[0] * 1.3, c[1] * 1.15, c[2] * 0.8]
      BLOCO.Add([p[2], 32, 0])
    :?p[1] = "caixa"
      BLOCO.Add([p[2], 64, 0])
    :
      BLOCO.Add(null)
    paredes.Add(c)
  for l = 0 .. 15
    var k = 0.3 + l * 0.062
    var a = []
    var j = []
    for c : paredes
      a.Add(Tinta(c, k))
      j.Add(Tinta(c, k * 0.55))
    PINTA.Add(a)
    JUNTA.Add(j)
    a = []
    for c : ARTE.PISOS
      a.Add(Tinta(color.ToRGB(c), k * 0.85))
    PLANO.Add(a)
    a = []
    for c : FIG.CORES
      a.Add(Tinta(c, 0.55 + l * 0.03))
    TOM.Add(a)
  for y = 0 .. H - 1
    CEU.Add(Tinta([70, 84, 128], 0.45 + 0.8 * y / H))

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

// ---------------------------------------------------------------- desenho

// Põe as letras de uma tira de parede, menos nas juntas.
func Salpica(x, y0, y1, u, v, passo, junta)
  var g = GRAO[math.Min(4095, math.FloorToInt(passo * FV))]
  var c = math.FloorToInt(u / g) * 73
  var o = y0 * W + x
  for y = y0 .. y1 - 1
    ?tela[o] = junta
      sinal[o] = -1
    :
      sinal[o] = (c + math.FloorToInt(v / g / 2) * 151) % 4096
    v = v + passo
    o = o + W

// Uma tira de parede na coluna x, de y0 até antes de y1. (u, v) é o lugar na
// parede, em unidades do mapa, no meio da linha y0; `passo` é o que v anda por linha.
func Tira(x, y0, y1, i, u, v, passo, luz)
  ?y0 >= y1
    return
  var tipo = ARTE.PAREDES[i][1]
  ?tipo = "luz"
    luz = 15
  var c = PINTA[luz][i]
  var o = y0 * W + x
  var bloco = BLOCO[i]
  ?bloco = null
    for y = y0 .. y1 - 1
      tela[o] = c
      o = o + W
    ?tipo = "botao" & math.Abs(u - math.Floor(u / 64) * 64 - 32) < 14
      // O botão da parede, na altura da mão.
      o = y0 * W + x
      for y = y0 .. y1 - 1
        var h = v - math.Floor(v / 128) * 128
        ?h > 56 & h < 88
          tela[o] = TOM[15][7]
        v = v + passo
        o = o + W
      v = v - (y1 - y0) * passo
    Salpica(x, y0, y1, u, v, passo, TOM[15][7])
    return
  // A junta tem 4 unidades, e nunca menos de uma letra.
  var j = JUNTA[luz][i]
  var larga = math.Max(4.0, passo / 2)
  var w = bloco[0]
  var h = bloco[1]
  // De longe, as juntas pequenas só picotariam a parede.
  var fileiras = h > passo * 4
  ?w < passo * 4 | !fileiras
    larga = 0.0
  var n = math.FloorToInt((v - passo) / h)
  var m = 0
  var em = 0.0
  var coluna = c
  var antes = -99999
  for y = y0 .. y1 - 1
    m = math.FloorToInt(v / h)
    ?m ! antes
      antes = m
      em = u + m % 2 * bloco[2]
      coluna = c
      ?em - math.Floor(em / w) * w < larga
        coluna = j
    ?m ! n & fileiras
      tela[o] = j
    :
      tela[o] = coluna
    n = m
    v = v + passo
    o = o + W
  Salpica(x, y0, y1, u, v - (y1 - y0) * passo, passo, j)

func Vazio(x, y0, y1)
  ?y0 < y1
    for y = y0 .. y1 - 1
      tela[y * W + x] = 0
      sinal[y * W + x] = -1

// O chão ou o teto, na altura h a partir dos olhos: mais escuro longe.
func Plano(x, y0, y1, i, h, luz)
  ?y0 < y1
    var s = (x + 0.5 - W / 2) / FOCO
    var dx = co + se * s
    var dy = se - co * s
    for y = y0 .. y1 - 1
      var z = math.Abs(h * FV / (y + 0.5 - MEIO))
      var g = GRAO[math.Min(4095, math.FloorToInt(z))]
      var o = y * W + x
      tela[o] = PLANO[math.Clamp(luz - math.FloorToInt(z * 0.012), 0, 15)][i]
      sinal[o] = (math.FloorToInt((px + z * dx) / g) * 73 + math.FloorToInt((py + z * dy) / g) * 151) % 4096

func Ceu(x, y0, y1)
  ?y0 < y1
    var c = (x - math.RoundToInt(ang * FOCO)) * 73
    for y = y0 .. y1 - 1
      tela[y * W + x] = CEU[y]
      sinal[y * W + x] = (c + y * 151) % 4096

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
  var p1 = W / 2 + s1 * FOCO / z1
  var p2 = W / 2 + s2 * FOCO / z2
  var x1 = math.Max(0, math.CeilToInt(p1 - 0.5))
  var x2 = math.Min(W - 1, math.CeilToInt(p2 - 0.5) - 1)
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
  var forro = -1           // de cada parte, a textura, ou -1
  ?tc > 0
    forro = FORRO[f]
  var piso = -1
  ?tf < 0
    piso = PISO[f]
  var meio = -1
  var cima = -1
  var base = -1
  var ac = 0.0
  var af = 0.0
  var vm = 0.0
  var vc = 0.0
  var vb = 0.0
  ?a < 0
    ?LADOS[d + 4] >= 0
      meio = LADOS[d + 4]
      vm = tc
      ?marcas / 16 % 2 = 1         // presa no chão
        vm = tf + ARTE.PAREDES[meio][3]
  :
    ac = TETO[a] - pz
    af = CHAO[a] - pz
    ?ac < tc & !(ceu & FORRO[a] < 0) & LADOS[d + 2] >= 0
      cima = LADOS[d + 2]
      vc = ac + ARTE.PAREDES[cima][3]
      ?marcas / 8 % 2 = 1
        vc = tc
    ?af > tf & LADOS[d + 3] >= 0
      base = LADOS[d + 3]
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
      var esc = FV * iz
      var luz = clara + quina - math.FloorToInt(0.007 / iz)
      ?x = risco
        luz = luz - 4
      luz = math.Clamp(luz, 0, 15)
      var yc = MEIO - math.RoundToInt(tc * esc)
      var yf = MEIO - math.RoundToInt(tf * esc)
      // O teto e o chão deste setor, até a parede.
      var corte = math.Clamp(yc, t, b)
      ?ceu
        Ceu(x, t, corte)
      :?forro >= 0
        Plano(x, t, corte, forro, tc, math.Min(clara - 2, 15))
      :
        Vazio(x, t, corte)
      t = corte
      corte = math.Clamp(yf, t, b)
      ?piso >= 0
        Plano(x, corte, b, piso, tf, math.Min(clara, 15))
      :
        Vazio(x, corte, b)
      b = corte
      var passo = 1 / esc
      var u = uz / iz
      ?a < 0
        ?meio >= 0
          Tira(x, t, b, meio, u, vm + desce - (MEIO - t - 0.5) * passo, passo, luz)
        :
          Vazio(x, t, b)
        t = b
      :
        ?ac < tc
          corte = math.Clamp(MEIO - math.RoundToInt(ac * esc), t, b)
          ?cima >= 0
            Tira(x, t, corte, cima, u, vc + desce - (MEIO - t - 0.5) * passo, passo, luz)
          :
            Vazio(x, t, corte)
          t = corte
        ?af > tf
          corte = math.Clamp(MEIO - math.RoundToInt(af * esc), t, b)
          ?base >= 0
            Tira(x, corte, b, base, u, vb + desce - (MEIO - corte - 0.5) * passo, passo, luz)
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
  for i = 0 .. W - 1
    alto[i] = 0
    baixo[i] = H
    recortes[i] = 0
  abertas = W
  co = math.Cos(ang)
  se = math.Sin(ang)
  No(NOS.Count() / 14 - 1)
  Figuras()
  ?modo = 0
    Mao()

// ---------------------------------------------------------------- figuras

// Guarda uma figura para este quadro, atrás das que estão mais perto.
func Poe(x, y, z, f, luz, branca)
  var dx = x - px
  var dy = y - py
  var fundo = dx * co + dy * se
  var s = dx * se - dy * co
  ?fundo < 20 | math.Abs(s) > fundo + 60
    return
  var n = 0
  for g : figuras
    ?g[0] < fundo
      break
    n++
  figuras.Insert(n, [fundo, s, z, f, luz, branca])

func Figuras()
  figuras.Clear()
  for i = 0 .. cn.Count() - 1
    var f = cf[i]
    ?f ! null
      ?visto[cs[i]] = tempo
        var z = CHAO[cs[i]]
        ?cn[i] = 60
          z = TETO[cs[i]] - 68
        Poe(cx[i], cy[i], z, f, CLARO[cs[i]] / 16 + 3, ce[i] = 3 & ct[i] < 4)
  for b : bolas
    Poe(b[0], b[1], b[2], FIG.BOLA[tempo / 4 % 2], 15, false)
  for e : efeitos
    Poe(e[0], e[1], e[2], e[3][e[4] / 4], 15, false)
  for f : figuras
    Pinta(f[0], f[1], f[2], f[3], f[4], f[5])

// Quem acaba de ser ferido pisca em branco.
func Pinta(fundo, lado, z, f, luz, branca)
  var iz = 1.0 / fundo
  var w = f[0]
  var h = f[1]
  var p = f[2]
  var ex = FOCO * iz * f[3] / w          // letras da tela por letra da figura
  var ey = FV * iz * f[4] / h
  var s = TOM[math.Clamp(luz - math.FloorToInt(0.007 * fundo), 3, 15)]
  var x0 = W / 2 + lado * FOCO * iz - w * ex / 2
  var y0 = MEIO - (z + f[4] - pz) * FV * iz
  var x1 = math.Max(0, math.CeilToInt(x0 - 0.5))
  var x2 = math.Min(W - 1, math.CeilToInt(x0 + w * ex - 0.5) - 1)
  var y1 = math.Max(0, math.CeilToInt(y0 - 0.5))
  var y2 = math.Min(H, math.CeilToInt(y0 + h * ey - 0.5))
  ?x1 > x2 | y1 >= y2
    return
  for x = x1 .. x2
    // O que a última parede à frente da figura deixou livre.
    var t = y1
    var b = y2
    var k = x * RECORTE
    var janela = -1
    ?recortes[x] > 0
      for i = k .. k + recortes[x] - 1
        ?recorteZ[i] <= iz
          break
        janela = recorteJ[i]
    ?janela >= 0
      t = math.Max(t, janela / 256)
      b = math.Min(b, janela % 256)
    ?t < b
      var u = math.Min(w - 1, math.FloorToInt((x + 0.5 - x0) / ex))
      for y = t .. b - 1
        k = p[math.Min(h - 1, math.FloorToInt((y + 0.5 - y0) / ey)) * w + u]
        ?k > 0
          ?branca
            k = 3
          tela[y * W + x] = s[k]
          sinal[y * W + x] = -1

// Um desenho já no tamanho da tela, com o pé na linha `y`: a arma e o clarão.
func Cola(f, x, y)
  var w = f[0]
  var p = f[2]
  x = x - w / 2
  y = y - f[1]
  for j = 0 .. f[1] - 1
    ?y + j < H
      for i = 0 .. w - 1
        ?p[j * w + i] > 0
          tela[(y + j) * W + x + i] = TOM[15][p[j * w + i]]
          sinal[(y + j) * W + x + i] = -1

func Mao()
  var dx = W / 2
  var dy = H
  ?armaT = 0 & (fwd ! 0 | lado ! 0)
    dx = dx + math.RoundToInt(math.Sin(tempo * 0.25) * 3)
    dy = dy + math.RoundToInt(math.Abs(math.Cos(tempo * 0.25)) * 1.5)
  // O recuo do tiro; na escopeta, a mão puxa a telha; a serra não para.
  var q = 0
  ?arma = SERRA
    q = tempo / 3 % 2
  :?arma = ESCOPETA
    ?armaT > 8 & armaT < 22
      q = 1
  :?armaT > CADENCIA[arma] - 6
    q = 1
  ?armaT > CADENCIA[arma] - 4 & (arma = PISTOLA | arma = ESCOPETA)
    Cola(FIG.M_CLARAO, dx, dy - MAOS[arma][q][1] + 2)
  Cola(MAOS[arma][q], dx, dy)

// As letras vizinhas de mesma cor são pintadas de uma vez.
func Mostra()
  var letras = SORTE[estilo]
  var i = 0
  for y = 0 .. H - 1
    var x0 = 0
    var cor = tela[i]
    var t = ""
    for x = 0 .. W - 1
      ?tela[i] ! cor
        Faixa(x0, y, x - x0, cor, t)
        x0 = x
        cor = tela[i]
        t = ""
      ?estilo > 0
        ?sinal[i] < 0
          t = t + "#"
        :
          t = t + letras[sinal[i]]
      i++
    Faixa(x0, y, W - x0, cor, t)

func Faixa(x, y, w, cor, t)
  draw.Bg(x, y, TINTA[cor], w, 1)
  ?estilo > 0
    >`@x@,@y@,@LETRA[cor]@,@t@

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
  var f = null
  var raio = 0
  var v = 0
  ?k >= 0
    f = B_FIG[k][0]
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
  ?f = null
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
      ?ct[i] > 8
        Estado(i, 1)
        ct[i] = 20
    :?e = 4
      ?k >= 0
        cf[i] = B_FIG[k][3]
        ce[i] = 5
      :
        ?ct[i] = 8
          Estouro(cx[i], cy[i], CHAO[cs[i]] + 20)
        ?ct[i] >= 20
          cf[i] = null
          ce[i] = 5
        :
          cf[i] = FIG.ESTOURO[ct[i] / 5]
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
  cf[i] = B_FIG[k][(tempo / 6 + i) % 2]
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
  var dx = px - cx[i]
  var dy = py - cy[i]
  var longe = math.Sqrt(dx * dx + dy * dy)
  ca[i] = math.Atan2(dy, dx)
  cf[i] = B_FIG[k][0]
  ?ct[i] >= B_MIRA[k]
    cf[i] = B_FIG[k][2]
  ?ct[i] = B_MIRA[k] & modo = 0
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
        efeitos.Add([b[0], b[1], b[2], FIG.EXPLODE, 0])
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
        cf[i] = null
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
      efeitos.Add([px + c * (perto - 18), py + s * (perto - 18), CHAO[cs[qual]] + 30 + rng % 12, FIG.SANGUE, 0])
      ?alcance < 100
        Toca(S_SOCO, 0.6)
    Fere(qual, dano)
  :
    var f = Raio(px, py, pz, px + c * alcance, py + s * alcance, pz)
    ?f <= 1
      var d = f * alcance - 6
      efeitos.Add([px + c * d, py + s * d, pz - 4 + rng % 8, FIG.FUMACA, 0])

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
var B_FUNDO = [W - 18, H - 27, 18, 5, "FUNDO"]
var mudou = false        // o botão do fundo já estava apertado?

func NoBotao(b, x, y)
  return x >= b[0] & y >= b[1] & x < b[0] + b[2] & y < b[1] + b[3]

func Botao(b)
  var meio = string.Sub("────────────────────", 0, b[2] - 2)
  >`@b[0]@,@b[1]@,#ffe0a0,╭@meio@╮
  >`@b[0]@,@b[1] + b[3] - 1@,#ffe0a0,╰@meio@╯
  for y = b[1] + 1 .. b[1] + b[3] - 2
    >`@b[0]@,@y@,#ffe0a0,│
    >`@b[0] + b[2] - 1@,@y@,#ffe0a0,│
  var rotulo = " " + b[4] + " "
  var n = string.Size(rotulo)
  var x = b[0] + (b[2] - n) / 2
  draw.Bg(x, b[1] + b[3] / 2, #202020, n, 1)
  >`@x@,@b[1] + b[3] / 2@,#ffe0a0,@rotulo@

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
  var fundo = keyboard.Down("v") | gamepad.Down("x")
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
      :?NoBotao(B_FUNDO, sx, sy)
        fundo = true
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
  ?fundo & !mudou
    estilo = (estilo + 1) % 3
    Avisa("Fundo: " + NOMES[estilo])
  mudou = fundo

// ---------------------------------------------------------------- painel

func Painel()
  ?doi > 0
    doi--
    draw.Bg(0, 0, #b01010, W, 1)
    draw.Bg(0, 0, #b01010, 2, H)
    draw.Bg(W - 2, 0, #b01010, 2, H)
  ?usouToque
    Botao(B_ATIRA)
    Botao(B_ABRE)
    Botao(B_ARMA)
    Botao(B_FUNDO)
  // A mira.
  ?modo = 0
    >`60,17,#ffffff,+
  draw.Bg(0, H, #17171c, W, 2)
  var cor = "#50e070"
  ?vida < 30
    cor = "#ff5040"
  :?vida < 60
    cor = "#ffc040"
  >`2,@H@,#a8b0bc,VIDA
  draw.Bg(7, H, #2c2c34, 20, 1)
  ?vida > 0
    draw.Bg(7, H, cor, math.Clamp((vida + 4) / 5, 1, 20), 1)
  >`28,@H@,@cor@,@vida@
  >`35,@H@,#a8b0bc,ESCUDO
  >`42,@H@,#70b0ff,@escudo@
  >`49,@H@,#a8b0bc,@ARMAS[arma]@
  ?arma = PISTOLA | arma = ESCOPETA
    >`58,@H@,#ffc040,@Municao(arma)@
  >`66,@H@,#a8b0bc,MONSTROS
  >`75,@H@,#ffffff,@mortes@/@total@
  ?chave
    draw.Bg(84, H, #3c60ff, 7, 1)
    >`85,@H@,#ffffff,CHAVE
  ?avisoT > 0
    avisoT--
    >`2,@H + 1@,#e8d8a0,@aviso@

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
