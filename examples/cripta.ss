// Cripta: tiro em primeira pessoa com corredores e monstros.
//
// Teclado: W/S ou ↑/↓ anda, ←/→ vira, A/D anda de lado, Shift corre,
//          Espaço ou Ctrl atira, Tab mostra o mapa, P pausa, M tira o som.
// Controle: analógico esquerdo anda, direito vira, R2/R1/✕ atira,
//          L1 corre, Share/Select mostra o mapa, Options pausa.
// Toque:   arraste no lado esquerdo para andar, no direito para mirar;
//          segure ATIRAR para atirar sem parar e arraste sem soltar para
//          mirar com precisão. SOM, MAPA e PAUSA no canto de cima. No terminal e
//          no Android, o mouse faz o mesmo: arraste com o botão esquerdo
//          e clique.
//
// Ache a saída verde de cada fase. O melhor tempo fica salvo no storage.
// Usa as extensões keyboard e gamepad (SPEC 15.6) e audio (SPEC 14.3) do
// mindstone. Com fones dá para ouvir de que lado cada monstro está.
config.title = "Cripta"
config.width = 120
config.height = 36
config.fps = 30
config.border = false
config.background = "#000000"

// ---------------------------------------------------------------- tela

var W = 120
var VH = 32          // linhas da vista 3D; o resto é o painel
var HOR = 16         // linha do horizonte
var PLANE = 0.66     // largura do plano da câmera (campo de visão de ~66°)
var FK = 90.9        // W / (2 * PLANE): colunas por unidade a distância 1
var WALLK = 50.0     // FK * 0.55: linhas por unidade (célula ~0,55 larga/alta)
var NL = 10          // níveis de luz das paredes

// ---------------------------------------------------------------- paleta
// Cada caractere das texturas é uma cor; "." é transparente.

var PALCH = ".kwWgGrRpPcsSbyoOmnNf"
var PALRGB = [[0, 0, 0], [20, 20, 22], [216, 212, 192], [255, 255, 255],
  [62, 107, 52], [116, 168, 90], [255, 58, 30], [140, 28, 28],
  [90, 42, 120], [154, 88, 200], [72, 224, 255], [92, 100, 112],
  [154, 164, 178], [90, 60, 34], [242, 208, 64], [255, 140, 26],
  [255, 230, 160], [255, 60, 200], [42, 46, 54], [74, 82, 96],
  [200, 144, 112]]
var PALC = []        // PALCH.Size() cores x 4 níveis de distância
var NP = 0

// Paredes: 1 pedra, 2 tijolo, 3 metal, 4 saída.
var WBASE = [[0, 0, 0], [108, 110, 126], [150, 76, 52], [80, 108, 126], [50, 200, 110]]
var WROWS = [1, 2, 4, 1, 1]        // fileiras de blocos na textura
var WOFF = [0, 0.5, 0.5, 0, 0]     // deslocamento das juntas a cada fileira
var WPAL = []
var FUNDO = []                     // cor de cada linha do teto e do chão

// ---------------------------------------------------------------- texturas

var T_RAST_A = null
var T_RAST_B = null
var T_RAST_ATK = null
var T_RAST_MORTO = null
var T_VIGIA_A = null
var T_VIGIA_B = null
var T_VIGIA_ATK = null
var T_VIGIA_MORTO = null
var T_COLOSSO_A = null
var T_COLOSSO_B = null
var T_COLOSSO_ATK = null
var T_COLOSSO_MORTO = null
var T_VIDA = null
var T_CARGA = null
var T_ORBE = null
var T_ARMA = null
var T_CLARAO = null

func MakeTex(rows)
  var data = []
  var tw = string.Size(rows[0])
  for r : rows
    for i = 0 .. tw - 1
      data.Add(string.IndexOf(PALCH, string.Sub(r, i, 1)))
  return [tw, rows.Count(), data]

func InitArt()
  NP = string.Size(PALCH)
  var f = 1.0
  for lv = 0 .. 3
    f = 1.0 - lv * 0.2
    for c : PALRGB
      PALC.Add(color.FromRGB(c[0] * f, c[1] * f, c[2] * f))
  var k = 0.0
  for t = 0 .. 4
    for l = 0 .. NL - 1
      k = 0.1 + 0.9 * l / (NL - 1)
      WPAL.Add(color.FromRGB(WBASE[t][0] * k, WBASE[t][1] * k, WBASE[t][2] * k))
      WPAL.Add(color.FromRGB(WBASE[t][0] * k * 0.55, WBASE[t][1] * k * 0.55, WBASE[t][2] * k * 0.55))
  for y = 0 .. VH - 1
    ?y < HOR
      k = 1.0 * (HOR - y) / HOR
      FUNDO.Add(color.FromRGB(14 + 26 * k, 14 + 26 * k, 20 + 34 * k))
    :
      k = 1.0 * (y - HOR) / (VH - HOR)
      FUNDO.Add(color.FromRGB(26 + 62 * k, 22 + 44 * k, 18 + 28 * k))

  T_RAST_A = MakeTex(["....gggg....",
    "...gGGGGg...",
    "..gGrGGrGg..",
    "..gGGGGGGg..",
    "..gGkwkwGg..",
    ".ggGGGGGGgg.",
    "gGg.gGGg.gGg",
    "gG..gGGg..Gg",
    "w...gGGg...w",
    "....gggg....",
    "...gg..gg...",
    "..gg....gg.."])
  T_RAST_B = MakeTex(["....gggg....",
    "...gGGGGg...",
    "..gGrGGrGg..",
    "..gGGGGGGg..",
    "..gGkwkwGg..",
    ".ggGGGGGGgg.",
    "gGg.gGGg.gGg",
    "Gg..gGGg..gG",
    ".w..gGGg..w.",
    "....gggg....",
    "....g..g....",
    "....gg.gg..."])
  T_RAST_ATK = MakeTex(["w..........w",
    "gG..gggg..Gg",
    "gGggGGGGggGg",
    "..gGrGGrGg..",
    "..gGGGGGGg..",
    "..gkkkkkkg..",
    "..gkwkwkwg..",
    ".ggGGGGGGgg.",
    "....gGGg....",
    "....gggg....",
    "...gg..gg...",
    "..gg....gg.."])
  T_RAST_MORTO = MakeTex(["............",
    "...gGGg.....",
    ".RRgGGgRRw..",
    "RRRRRRRRRRRR"])
  T_VIGIA_A = MakeTex(["...pppppp...",
    "..pPPPPPPp..",
    ".pPwwwwwwPp.",
    ".pwwwccwwwp.",
    "pPwwckkcwwPp",
    "pPwwckkcwwPp",
    ".pwwwccwwwp.",
    ".pPwwwwwwPp.",
    "..pPPPPPPp..",
    "...pPppPp...",
    "..p..pp..p..",
    ".p..p..p..p."])
  T_VIGIA_B = MakeTex(["...pppppp...",
    "..pPPPPPPp..",
    ".pPwwwwwwPp.",
    ".pwwwccwwwp.",
    "pPwwckkcwwPp",
    "pPwwckkcwwPp",
    ".pwwwccwwwp.",
    ".pPwwwwwwPp.",
    "..pPPPPPPp..",
    "...pPppPp...",
    "...p.pp.p...",
    "..p.p..p.p.."])
  T_VIGIA_ATK = MakeTex(["...pppppp...",
    "..pPPPPPPp..",
    ".pPwwwwwwPp.",
    ".pwwwrrwwwp.",
    "pPwwrmmrwwPp",
    "pPwwrmmrwwPp",
    ".pwwwrrwwwp.",
    ".pPwwwwwwPp.",
    "..pPPPPPPp..",
    "...pPppPp...",
    "..p..pp..p..",
    ".p..p..p..p."])
  T_VIGIA_MORTO = MakeTex(["............",
    "....pPPp....",
    ".RRpwcwpRR..",
    "RRRRRRRRRRRR"])
  T_COLOSSO_A = MakeTex([".....ssss.....",
    "....sSSSSs....",
    "....scSScs....",
    "....sSSSSs....",
    "..ssssssssss..",
    ".sSSSSccSSSSs.",
    "sSSsSccccSsSSs",
    "sSs.sSccSs.sSs",
    "sSs.sSSSSs.sSs",
    "sSs.sSSSSs.sSs",
    "SSS.ssssss.SSS",
    "....sSs.sSs...",
    "....sSs.sSs...",
    "....sSs.sSs...",
    "...sSSs.sSSs..",
    "...ssss.ssss.."])
  T_COLOSSO_B = MakeTex([".....ssss.....",
    "....sSSSSs....",
    "....scSScs....",
    "....sSSSSs....",
    "..ssssssssss..",
    ".sSSSSccSSSSs.",
    "sSSsSccccSsSSs",
    "sSs.sSccSs.sSs",
    "sSs.sSSSSs.sSs",
    "sSs.sSSSSs.sSs",
    "SSS.ssssss.SSS",
    "....sSs.sSs...",
    "...sSs...sSs..",
    "...sSs...sSs..",
    "..sSSs...sSSs.",
    "..ssss...ssss."])
  T_COLOSSO_ATK = MakeTex(["SSS..ssss..SSS",
    "sSs.sSSSSs.sSs",
    "sSs.sySSys.sSs",
    "sSs.sSSSSs.sSs",
    ".sssssssssss..",
    "..sSSSyySSSs..",
    "..sSSyyyySSs..",
    "..sSSSyySSs...",
    "...sSSSSSs....",
    "...sSSSSSs....",
    "....ssssss....",
    "....sSs.sSs...",
    "....sSs.sSs...",
    "....sSs.sSs...",
    "...sSSs.sSSs..",
    "...ssss.ssss.."])
  T_COLOSSO_MORTO = MakeTex([
    "..............",
    "...sSSs..Ss...",
    ".sSSssSSsSSs..",
    "ssssssssssssss"])
  T_VIDA = MakeTex([".kkkkkk.",
    "kWWWWWWk",
    "kWWrrWWk",
    "kWrrrrWk",
    "kWWrrWWk",
    "kWWWWWWk",
    ".kkkkkk."])
  T_CARGA = MakeTex([".bbbbbb.",
    "byyyyyyb",
    "bycccyyb",
    "byyyyyyb",
    "bbbbbbbb",
    ".b....b."])
  T_ORBE = MakeTex([".mm.",
    "mWWm",
    "mWWm",
    ".mm."])
  T_ARMA = MakeTex([".........kkkk.........",
    "........kNccNk........",
    "........kNccNk........",
    ".......kNNccNNk.......",
    ".......kNNNNNNk.......",
    "......kNNnnnnNNk......",
    ".....kknNnnnnNnkk.....",
    "....kffkNNNNNNkffk....",
    "...kfffkknnnnkkfffk...",
    "..kfffffk....kfffffk.."])
  T_CLARAO = MakeTex(["...yOOy...",
    ".yOWWWWOy.",
    "..oyWWyo..",
    "....oo...."])

// ---------------------------------------------------------------- fases
// # pedra, B tijolo, M metal, X saída, P jogador, r rastejante, v vigia,
// C colosso, h vida, a carga.

var FASES = [
  ["Os portões", [
    "########################",
    "#P....#.........#......#",
    "#.....#..r......#..a...#",
    "#..#..#.........#......#",
    "#..#..####.######..r...#",
    "#......................#",
    "######.###BBBBBB.......#",
    "#h...#.#..B....B###.####",
    "#....#.#..B.r..B.......#",
    "#....#....B....B.......#",
    "#.r..####.BB.BBB...v...#",
    "#......................#",
    "###.########.###########",
    "#a..#......#.....#.....#",
    "#...#..r...#..r..#..h..#",
    "#..........#...........X",
    "#...#......#.....#.....#",
    "########################"]],
  ["Galerias", [
    "############################",
    "#P.....B.......B...........#",
    "#......B...v...B....r......#",
    "#..BB..B.......B...........#",
    "#..BB..BBBB.BBBB..BBBBBBB..#",
    "#..........................#",
    "BBBB.BBBBB...MMMMM...BBBB.BB",
    "B....B...B...M...M...B.....B",
    "B.a..B.r.B...M.h.M...B..v..B",
    "B....B...B...M...M...B.....B",
    "B....B...BB.MMM.MMM.BB.....B",
    "B..r.......................B",
    "BB.BBBBBBBBBB.....BBBBBBB.BB",
    "B.......B...........B......B",
    "B...v...B..r.....r..B...a..B",
    "B.......B...........B......B",
    "B.h.....BBBBB...BBBBB...r..B",
    "B..........................B",
    "BBBBBBBBBBBBBBBBBBBBBBBBBBXB"]],
  ["O fosso", [
    "MMMMMMMMMMMMMMMMMMMMMMMMMMMMMM",
    "MP.......M..........M........M",
    "M........M....v.....M...a....M",
    "M..MMMM..M..........M........M",
    "M..M..M..MMMM.MMMMMMM..MMMM..M",
    "M..M.hM......................M",
    "M..M..MMMMM..MMMMMM..MMM.MMMMM",
    "M..........r..M....M...M.....M",
    "MMMMMM.MMMMM..M.C..M.r.M..v..M",
    "M....M.M...M..M....M...M.....M",
    "M.a..M.M.C.M..MM.MMM...M.....M",
    "M....M.M...M.................M",
    "M..r...M...MMMMMMMMMMMMMM..MMM",
    "M....M.MM.MM............M....M",
    "MMMMMM......v.....r.....M.h..M",
    "M......MMMMMMMMMM..MMMMMM....M",
    "M..v...M........M..M.........M",
    "M......M...C....M..M..r...C..M",
    "M..a...M........M..M.........M",
    "M......MMMMM..MMM..MMMMMMM.MMM",
    "M.........................h.aM",
    "MMMMMMMMMMMMMMMMMMMMMMMMMMMXMM"]]]

// ---------------------------------------------------------------- som
// Tudo é gerado aqui, sem arquivos.

var S_TIRO = null
var S_VAZIO = null
var S_ACERTO = null
var S_PASSO = null
var S_DOR = null
var S_CORACAO = null
var S_VIDA = null
var S_CARGA = null
var S_PESADO = null
var S_ACORDA = []     // um por tipo de monstro, como nos dois seguintes
var S_ATAQUE = []
var S_MORTE = []
var S_FASE = null
var S_FIM = null
var S_VITORIA = null
var MUSICA = []       // camadas de mesma duração, tocadas juntas
var VMUSICA = [0.3, 0.22, 0.16]
var mudo = storage.Get("mudo", 0) = 1
var acordaT = 0       // frames até outro monstro poder rosnar

func InitSom()
  audio.AddSynth("baque", "noise", 0, 0.12, 0, 0.04)
  audio.AddSynth("estrondo", "noise", 0, 0.6, 0, 0.15)
  audio.AddSynth("rosnado", "saw", 0.03, 0.25, 0.4, 0.15)
  audio.AddSynth("sino", "triangle", 0.01, 0.5, 0.15, 0.4)

  S_TIRO = audio.Frequencies([2100, 1500, 1050, 720, 480, 300], 0.022, "saw")
  S_VAZIO = audio.Frequencies([240, 0, 160], 0.02)
  S_ACERTO = audio.Note("C5", 0.09, "baque")
  S_PASSO = audio.Note("A2", 0.09, "baque")
  S_DOR = audio.Frequencies([230, 190, 150, 115], 0.045, "saw")
  S_CORACAO = audio.Frequencies([98, 0, 0, 82], 0.07, "square")
  S_VIDA = audio.Notes(["C5", "E5", "G5"], 0.07, "chip")
  S_CARGA = audio.Notes(["G4", "D5"], 0.07, "chip")
  S_PESADO = audio.Note("C2", 0.2, "baque")

  S_ACORDA.Add(audio.Notes(["E3", "D#3", "A2"], 0.11, "rosnado"))
  S_ACORDA.Add(audio.Notes(["B4", "F5", "C5", "F#5"], 0.07, "sino"))
  S_ACORDA.Add(audio.Notes([["C2", "F#2"], ["B1", "F2"]], 0.35, "rosnado"))
  S_ATAQUE.Add(audio.Frequencies([520, 300, 180], 0.04, "saw"))
  S_ATAQUE.Add(audio.Frequencies([420, 520, 640, 780, 940], 0.03, "triangle"))
  S_ATAQUE.Add(audio.Note("E2", 0.4, "estrondo"))
  S_MORTE.Add(audio.Frequencies([330, 280, 220, 170, 120, 85], 0.05, "saw"))
  S_MORTE.Add(audio.Frequencies([1400, 700, 1100, 520, 800, 300, 400, 150], 0.045, "square"))
  S_MORTE.Add(audio.Note("C2", 1.0, "estrondo"))

  S_FASE = audio.Notes(["A3", "C4", "E4", "A4"], 0.11, "chip")
  S_FIM = audio.Notes([["A2", "C3", "E3"], ["G2", "A#2", "D3"], ["F2", "G#2", "C3"], ["E2", "G2", "B2"]], 0.45, "lead")
  S_VITORIA = audio.Notes(["A3", "C#4", "E4", "A4", 0, "E4", ["A3", "C#4", "E4", "A4"], ["A3", "C#4", "E4", "A4"]], 0.16, "lead")

  // 12,8 segundos: acordes, baixo e um sino distante.
  MUSICA.Add(audio.Notes([["A3", "E4", "C5"], ["A3", "F4", "C5"], ["G#3", "E4", "B4"], ["A3", "E4", "C5"],
    ["D4", "A4", "F5"], ["A#3", "F4", "D5"], ["G#3", "D4", "B4"], ["E3", "B3", "G#4"]], 1.6, "pad"))
  MUSICA.Add(audio.Notes(["A3", 0, 0, "A3", 0, "C4", 0, 0, "F3", 0, 0, "F3", 0, "A3", 0, 0,
    "E3", 0, 0, "E3", 0, "G#3", 0, 0, "A3", 0, 0, "A3", 0, "E3", 0, 0,
    "D3", 0, 0, "D3", 0, "F3", 0, 0, "A#3", 0, 0, "A#3", 0, "F3", 0, 0,
    "B3", 0, 0, "B3", 0, "G#3", 0, 0, "E3", 0, "E3", 0, "F3", 0, "G#3", 0], 0.2, "bass"))
  MUSICA.Add(audio.Notes([0, "E5", 0, 0, 0, "C5", 0, "B4", 0, 0, "E5", 0, 0, 0, 0, 0,
    0, "A5", 0, "F5", 0, 0, "D5", 0, 0, "B4", 0, 0, "G#4", 0, 0, 0], 0.4, "sino"))
  for m : MUSICA
    m.loop = true
  ?mudo
    audio.volume = 0

// Cada fase toca a mesma música mais grave e mais lenta.
func TocaMusica()
  S_FIM.Stop()
  S_VITORIA.Stop()
  VolumeMusica(1)
  for i = 0 .. 2
    MUSICA[i].Stop()
    MUSICA[i].pitch = 1.0 - (nivel - 1) * 0.08
    MUSICA[i].Play()

func VolumeMusica(v)
  for i = 0 .. 2
    MUSICA[i].volume = VMUSICA[i] * v

func ParaMusica()
  for m : MUSICA
    m.Stop()

func Toca(som, volume)
  som.volume = volume
  som.Play()

// Um som no mapa: mais baixo longe e do lado de onde vem.
func TocaEm(som, volume, x, y)
  var dx = x - px
  var dy = y - py
  var d = math.Sqrt(dx * dx + dy * dy)
  som.pan = 0
  ?d > 0.3
    som.pan = math.Clamp((dy * dirX - dx * dirY) / d, -1, 1) * 0.8
  Toca(som, volume * math.Clamp(1.1 - d / 14, 0.1, 1))

func TrocaSom()
  mudo = !mudo
  ?mudo
    audio.volume = 0
    storage.Set("mudo", 1)
    msg = "Som desligado"
  :
    audio.volume = 1
    storage.Set("mudo", 0)
    msg = "Som ligado"
  msgT = 45

// ---------------------------------------------------------------- mapa

var mapa = []
var MW = 0
var MH = 0
var nivel = 1
// monstro: [tipo, x, y, vida, acordado, recarga, dano, passo, vivo, vê, ataque, rosnou]
var monstros = []
// item: [tipo, x, y, ativo]   tipo 1 vida, 2 carga
var itens = []
// orbe: [x, y, vx, vy, ativo]
var orbes = []

func LoadLevel(n)
  var rows = FASES[n - 1][1]
  var ch = ""
  var t = 0
  MW = string.Size(rows[0])
  MH = rows.Count()
  mapa.Clear()
  monstros.Clear()
  itens.Clear()
  orbes.Clear()
  for y = 0 .. MH - 1
    for x = 0 .. MW - 1
      ch = string.Sub(rows[y], x, 1)
      t = string.IndexOf(".#BMX", ch)
      ?t < 0
        t = 0
      mapa.Add(t)
      ?string.Equals(ch, "P")
        px = x + 0.5
        py = y + 0.5
      :?string.Equals(ch, "r")
        monstros.Add([1, x + 0.5, y + 0.5, 3, false, 0, 0, 0.0, true, false, 0, false])
      :?string.Equals(ch, "v")
        monstros.Add([2, x + 0.5, y + 0.5, 2, false, 30, 0, 0.0, true, false, 0, false])
      :?string.Equals(ch, "C")
        monstros.Add([3, x + 0.5, y + 0.5, 9, false, 0, 0, 0.0, true, false, 0, false])
      :?string.Equals(ch, "h")
        itens.Add([1, x + 0.5, y + 0.5, true])
      :?string.Equals(ch, "a")
        itens.Add([2, x + 0.5, y + 0.5, true])
  ang = 0.0
  // Começa virado para o lado mais aberto.
  ?Cell(px + 1, py) > 0
    ang = math.pi / 2
  nivel = n
  mortos = 0
  banner = 90
  saiu = false
  TocaMusica()

func Cell(x, y)
  var cx = math.FloorToInt(x)
  var cy = math.FloorToInt(y)
  ?cx < 0 | cy < 0 | cx >= MW | cy >= MH
    return 1
  return mapa[cy * MW + cx]

// ---------------------------------------------------------------- estado

var px = 1.5
var py = 1.5
var ang = 0.0
var dirX = 1.0
var dirY = 0.0
var plX = 0.0
var plY = 0.66
var vida = 100
var carga = 40
var mortos = 0
var recarga = 0       // frames até o próximo tiro
var clarao = 0        // frames do clarão do tiro
var dorT = 0          // frames da borda vermelha
var pegouT = 0        // frames da borda amarela
var passo = 0.0       // balanço da arma
var banner = 0
var msg = ""
var msgT = 0
var estado = 1        // 1 jogando, 2 morto, 3 venceu
var pausa = false
var verMapa = false
var saiu = false
var tempo = 0
var melhor = storage.Get("melhor", 0)
var zbuf = []
var vis = []

?loc.begin
  InitArt()
  InitSom()
  for i = 0 .. W - 1
    zbuf.Add(100.0)
  LoadLevel(1)
  msg = "WASD/setas: andar   ←→: virar   Espaço: atirar   Tab: mapa"
  msgT = 240

// ---------------------------------------------------------------- entrada

var fwd = 0.0
var lado = 0.0
var giro = 0.0
var olhar = 0.0       // colunas arrastadas para mirar neste frame
var usouToque = false // os controles de toque só aparecem depois do 1º toque
var olharX = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0]
// Áreas de toque: analógico à esquerda de STICK_W, botões na direita.
var STICK_W = 40
var FX = 98
var FY = 21
var FW = 19
var FH = 9
var MX = 86
var SX = 74
var PX = 98
var BY = 1
var BW = 10
var BH = 3

func InBox(x, y, bx, by, bw, bh)
  return x >= bx & x < bx + bw & y >= by & y < by + bh

// Um dedo que começou num botão não anda, e só o do ATIRAR mira.
func OnButton(x, y)
  return InBox(x, y, FX, FY, FW, FH) | InBox(x, y, SX, BY, BW, BH) | InBox(x, y, MX, BY, BW, BH) | InBox(x, y, PX, BY, BW, BH)

// Quantas colunas o dedo andou desde o frame anterior.
func Arraste(i)
  var andou = 0
  ?!touch.Pressed(i)
    andou = touch.X(i) - olharX[i]
  olharX[i] = touch.X(i)
  return andou

// O ATIRAR está seguro, mesmo com o dedo já fora dele?
func Atirando()
  for i = 0 .. 9
    ?touch.Down(i) & InBox(touch.StartX(i), touch.StartY(i), FX, FY, FW, FH)
      return true
  return false

func ReadTouch()
  var sx = 0
  var sy = 0
  olhar = 0.0
  ?touch.Pressed() & !usouToque
    usouToque = true
    msg = "Esquerda: andar   Direita: mirar   ATIRAR: segure e arraste"
    msgT = 150
  for i = 0 .. 9
    ?touch.Down(i)
      sx = touch.StartX(i)
      sy = touch.StartY(i)
      ?InBox(sx, sy, FX, FY, FW, FH)
        // Mais fino que a mira livre: quem atira já tem um alvo.
        atira = true
        olhar = olhar + Arraste(i) * 0.5
      :?OnButton(sx, sy)
      :?sx < STICK_W
        lado = lado + math.Clamp((touch.X(i) - sx) / 8.0, -1, 1)
        fwd = fwd - math.Clamp((touch.Y(i) - sy) / 4.0, -1, 1)
      :
        olhar = olhar + Arraste(i)
  fwd = math.Clamp(fwd, -1, 1)
  lado = math.Clamp(lado, -1, 1)
var atira = false
var corre = false

func ReadInput()
  fwd = 0.0
  lado = 0.0
  giro = 0.0
  ?keyboard.Down("w") | keyboard.Down("up") | gamepad.Down("up")
    fwd = fwd + 1
  ?keyboard.Down("s") | keyboard.Down("down") | gamepad.Down("down")
    fwd = fwd - 1
  ?keyboard.Down("d")
    lado = lado + 1
  ?keyboard.Down("a")
    lado = lado - 1
  ?keyboard.Down("right") | gamepad.Down("right")
    giro = giro + 1
  ?keyboard.Down("left") | gamepad.Down("left")
    giro = giro - 1
  ?math.Abs(gamepad.ly) > 0.2
    fwd = fwd - gamepad.ly
  ?math.Abs(gamepad.lx) > 0.2
    lado = lado + gamepad.lx
  ?math.Abs(gamepad.rx) > 0.15
    giro = giro + gamepad.rx * 1.3
  fwd = math.Clamp(fwd, -1, 1)
  lado = math.Clamp(lado, -1, 1)
  giro = math.Clamp(giro, -1.3, 1.3)
  atira = keyboard.Down("space") | keyboard.Down("ctrl") | gamepad.r2 > 0.4
  atira = atira | gamepad.Down("r1") | gamepad.Down("a")
  corre = keyboard.Down("shift") | gamepad.Down("l1") | gamepad.Down("l3")
  ReadTouch()

// ---------------------------------------------------------------- jogador

func MovePlayer(dx, dy)
  var nx = px + dx
  var ny = py + dy
  var t = Cell(nx + math.Sign(dx) * 0.25, py)
  ?t = 0
    px = nx
  :?t = 4
    saiu = true
  t = Cell(px, ny + math.Sign(dy) * 0.25)
  ?t = 0
    py = ny
  :?t = 4
    saiu = true

func Hurt(n)
  ?estado ! 1
    return
  vida = vida - n
  dorT = 6
  ?vida <= 0
    vida = 0
    estado = 2
    ParaMusica()
    Toca(S_FIM, 0.45)
  :
    Toca(S_DOR, 0.35)

func Shoot()
  var alvo = null
  var melhorD = zbuf[W / 2]
  var inv = 1.0 / (plX * dirY - dirX * plY)
  var rx = 0.0
  var ry = 0.0
  var tX = 0.0
  var tY = 0.0
  var sx = 0.0
  var largura = 0.0
  carga--
  recarga = 6
  clarao = 3
  Toca(S_TIRO, 0.28)
  for m : monstros
    ?m[8]
      rx = m[1] - px
      ry = m[2] - py
      tX = inv * (dirY * rx - dirX * ry)
      tY = inv * (-plY * rx + plX * ry)
      ?tY > 0.2 & tY < melhorD
        sx = W / 2 * (1 + tX / tY)
        largura = FK * 0.7 / tY
        ?math.Abs(sx - W / 2) < largura / 2
          alvo = m
          melhorD = tY
      // O barulho acorda quem está por perto.
      ?rx * rx + ry * ry < 49
        m[4] = true
  ?alvo
    alvo[3] = alvo[3] - 1
    alvo[6] = 4
    alvo[4] = true
    ?alvo[3] <= 0
      alvo[8] = false
      mortos++
      TocaEm(S_MORTE[alvo[0] - 1], 0.33, alvo[1], alvo[2])
    :
      TocaEm(S_ACERTO, 0.35, alvo[1], alvo[2])

func UpdatePlayer()
  var vel = 0.075
  ?corre
    vel = 0.12
  ang = ang + giro * 0.065 + olhar * 0.045
  dirX = math.Cos(ang)
  dirY = math.Sin(ang)
  plX = -dirY * PLANE
  plY = dirX * PLANE
  ?fwd ! 0 | lado ! 0
    MovePlayer((dirX * fwd - dirY * lado) * vel, (dirY * fwd + dirX * lado) * vel)
    ?math.FloorToInt((passo + vel * 2.2) / math.pi) > math.FloorToInt(passo / math.pi)
      Toca(S_PASSO, 0.22)
    passo = passo + vel * 2.2
  ?recarga > 0
    recarga--
  ?atira & recarga = 0
    ?carga > 0
      Shoot()
    :?keyboard.Pressed("space") | gamepad.Pressed("r1") | gamepad.Pressed("a") | touch.PressedIn(FX, FY, FW, FH)
      msg = "Sem carga! Procure as baterias amarelas."
      msgT = 60
      Toca(S_VAZIO, 0.4)
  for it : itens
    ?it[3] & math.Abs(it[1] - px) < 0.5 & math.Abs(it[2] - py) < 0.5
      ?it[0] = 1 & vida < 100
        vida = math.Min(vida + 25, 100)
        it[3] = false
        pegouT = 5
        msg = "+25 de vida"
        msgT = 45
        Toca(S_VIDA, 0.4)
      :?it[0] = 2 & carga < 99
        carga = math.Min(carga + 15, 99)
        it[3] = false
        pegouT = 5
        msg = "+15 de carga"
        msgT = 45
        Toca(S_CARGA, 0.4)
  ?vida < 30 & vida > 0 & time % 28 = 0
    Toca(S_CORACAO, 0.3)

// ---------------------------------------------------------------- monstros

func Sees(ax, ay, bx, by)
  var dx = bx - ax
  var dy = by - ay
  var n = math.FloorToInt(math.Sqrt(dx * dx + dy * dy) * 3) + 1
  for i = 1 .. n
    ?Cell(ax + dx * i / n, ay + dy * i / n) > 0
      return false
  return true

func MoveMonster(m, dx, dy)
  var nx = m[1] + dx
  var ny = m[2] + dy
  ?Cell(nx + math.Sign(dx) * 0.3, m[2]) = 0
    m[1] = nx
  ?Cell(m[1], ny + math.Sign(dy) * 0.3) = 0
    m[2] = ny

func UpdateMonsters()
  var dx = 0.0
  var dy = 0.0
  var d = 0.0
  var vel = 0.0
  var i = 0
  ?acordaT > 0
    acordaT--
  for m : monstros
    i++
    ?m[8]
      dx = px - m[1]
      dy = py - m[2]
      d = math.Sqrt(dx * dx + dy * dy)
      ?(time + i) % 6 = 0
        m[9] = d < 14 & Sees(m[1], m[2], px, py)
        ?m[9] & d < 9 | d < 2.5
          m[4] = true
      ?m[5] > 0
        m[5]--
      ?m[6] > 0
        m[6]--
      ?m[10] > 0
        m[10]--
      // Um tiro acorda vários de uma vez: só o primeiro rosna.
      ?m[4] & !m[11]
        m[11] = true
        ?acordaT = 0
          TocaEm(S_ACORDA[m[0] - 1], 0.5, m[1], m[2])
          acordaT = 10
      ?m[4] & d > 0.01
        ?m[0] = 1
          vel = 0.05
          ?d > 0.7
            MoveMonster(m, dx / d * vel, dy / d * vel)
            m[7] = m[7] + 0.15
          :?m[5] = 0
            TocaEm(S_ATAQUE[0], 0.35, m[1], m[2])
            Hurt(6 + rng % 5)
            m[5] = 22
            m[10] = 8
        :?m[0] = 3
          vel = 0.032
          ?d > 0.95
            MoveMonster(m, dx / d * vel, dy / d * vel)
            ?math.FloorToInt((m[7] + 0.08) / 2) > math.FloorToInt(m[7] / 2)
              TocaEm(S_PESADO, 0.6, m[1], m[2])
            m[7] = m[7] + 0.08
          :?m[5] = 0
            TocaEm(S_ATAQUE[2], 0.4, m[1], m[2])
            Hurt(15 + rng % 6)
            m[5] = 40
            m[10] = 10
        :
          vel = 0.03
          ?d > 5
            MoveMonster(m, dx / d * vel, dy / d * vel)
          :?d < 3
            MoveMonster(m, -dx / d * vel, -dy / d * vel)
          m[7] = m[7] + 0.1
          ?m[5] = 0 & m[9] & d < 12
            orbes.Add([m[1], m[2], dx / d * 0.11, dy / d * 0.11, true])
            TocaEm(S_ATAQUE[1], 0.4, m[1], m[2])
            m[5] = 60 + rng % 40
            m[10] = 8
  for o : orbes
    ?o[4]
      o[0] = o[0] + o[2]
      o[1] = o[1] + o[3]
      ?Cell(o[0], o[1]) > 0
        o[4] = false
      :?math.Abs(o[0] - px) < 0.3 & math.Abs(o[1] - py) < 0.3
        o[4] = false
        Hurt(8 + rng % 5)
  ?time % 90 = 0 & orbes.Count() > 0
    for i = orbes.Count() - 1 .. 0
      ?!orbes[i][4]
        orbes.RemoveAt(i)

// ---------------------------------------------------------------- desenho

func RenderWalls()
  var cam = 0.0
  var rdx = 0.0
  var rdy = 0.0
  var mx = 0
  var my = 0
  var sx = 0
  var sy = 0
  var ddx = 0.0
  var ddy = 0.0
  var sdx = 0.0
  var sdy = 0.0
  var t = 0
  var s = 0
  var dist = 0.0
  var u = 0.0
  var uu = 0.0
  var alt = 0.0
  var topo = 0.0
  var lv = 0
  var base = 0
  var nr = 1
  var bh = 0.0
  var y0 = 0.0
  var ya = 0
  var yb = 0
  var c = ""
  for y = 0 .. VH - 1
    draw.Bg(0, y, FUNDO[y], W, 1)
  for x = 0 .. W - 1
    cam = 2.0 * x / W - 1
    rdx = dirX + plX * cam
    rdy = dirY + plY * cam
    mx = math.FloorToInt(px)
    my = math.FloorToInt(py)
    ddx = 1000000.0
    ?rdx ! 0
      ddx = math.Abs(1 / rdx)
    ddy = 1000000.0
    ?rdy ! 0
      ddy = math.Abs(1 / rdy)
    ?rdx < 0
      sx = -1
      sdx = (px - mx) * ddx
    :
      sx = 1
      sdx = (mx + 1 - px) * ddx
    ?rdy < 0
      sy = -1
      sdy = (py - my) * ddy
    :
      sy = 1
      sdy = (my + 1 - py) * ddy
    t = 0
    for k = 0 .. 63
      ?sdx < sdy
        sdx = sdx + ddx
        mx = mx + sx
        s = 0
      :
        sdy = sdy + ddy
        my = my + sy
        s = 1
      t = mapa[my * MW + mx]
      ?t > 0
        break
    ?s = 0
      dist = sdx - ddx
      u = py + dist * rdy
    :
      dist = sdy - ddy
      u = px + dist * rdx
    u = u - math.Floor(u)
    ?dist < 0.05
      dist = 0.05
    zbuf[x] = dist
    alt = WALLK / dist
    topo = HOR - alt / 2
    lv = math.FloorToInt((1.05 - dist * 0.12) * (NL - 1))
    ?s = 1
      lv = lv - 2
    lv = math.Clamp(lv, 0, NL - 1)
    base = (t * NL + lv) * 2
    nr = WROWS[t]
    ?alt < 6
      nr = 1
    bh = alt / nr
    for b = 0 .. nr - 1
      y0 = topo + b * bh
      uu = u + (b % 2) * WOFF[t]
      uu = uu - math.Floor(uu)
      c = WPAL[base]
      ?t = 4
        ?(math.FloorToInt(uu * 5) + time / 3) % 2 = 0
          c = WPAL[base + 1]
      :?uu < 0.06 & alt > 4
        c = WPAL[base + 1]
      ya = math.Max(math.FloorToInt(y0), 0)
      yb = math.Min(math.FloorToInt(y0 + bh), VH)
      ?yb > ya
        draw.Bg(x, ya, c, 1, yb - ya)
        ?bh >= 3 & ya = math.FloorToInt(y0)
          draw.Bg(x, ya, WPAL[base + 1], 1, 1)

// Põe um sprite na lista de desenho, do mais longe para o mais perto.
func AddSprite(wx, wy, tex, ww, wh, zoff, flash)
  var inv = 1.0 / (plX * dirY - dirX * plY)
  var rx = wx - px
  var ry = wy - py
  var tX = inv * (dirY * rx - dirX * ry)
  var tY = inv * (-plY * rx + plX * ry)
  var i = 0
  ?tY < 0.2
    return
  for v : vis
    ?v[0] < tY
      break
    i++
  vis.Insert(i, [tY, W / 2 * (1 + tX / tY), tex, ww, wh, zoff, flash])

func DrawSprite(s)
  var tY = s[0]
  var tex = s[2]
  var tw = tex[0]
  var th = tex[1]
  var data = tex[2]
  var sw = FK * s[3] / tY
  var sh = WALLK * s[4] / tY
  var top = HOR + WALLK * (0.5 - s[5]) / tY - sh
  var x0 = s[1] - sw / 2
  var xa = math.Max(math.CeilToInt(x0), 0)
  var xb = math.Min(math.FloorToInt(x0 + sw), W - 1)
  var off = math.Min(math.FloorToInt(tY / 3.5), 3) * NP
  var tx = 0
  var ci = 0
  var runc = 0
  var runy = 0
  var ya = 0
  var yb = 0
  var yend = math.FloorToInt(top + sh)
  ?xb < xa | sh < 0.5
    return
  for cx = xa .. xb
    ?zbuf[cx] > tY
      tx = math.Clamp(math.FloorToInt((cx - x0) * tw / sw), 0, tw - 1)
      runc = 0
      runy = 0
      for ty = 0 .. th
        ?ty = th
          ci = -1
          ya = yend
        :
          ci = data[ty * tw + tx]
          ya = math.FloorToInt(top + ty * sh / th)
        ?ci ! runc
          ?runc > 0
            yb = math.Min(ya, VH)
            runy = math.Max(runy, 0)
            ?yb > runy
              ?s[6]
                draw.Bg(cx, runy, "#ffffff", 1, yb - runy)
              :
                draw.Bg(cx, runy, PALC[off + runc], 1, yb - runy)
          runc = ci
          runy = ya

func RenderSprites()
  var tex = null
  var z = 0.0
  var i = 0
  vis.Clear()
  for it : itens
    ?it[3]
      ?it[0] = 1
        AddSprite(it[1], it[2], T_VIDA, 0.34, 0.3, 0, false)
      :
        AddSprite(it[1], it[2], T_CARGA, 0.34, 0.26, 0, false)
  for o : orbes
    ?o[4]
      AddSprite(o[0], o[1], T_ORBE, 0.22, 0.22, 0.35, false)
  for m : monstros
    i++
    ?m[0] = 1
      ?!m[8]
        AddSprite(m[1], m[2], T_RAST_MORTO, 0.75, 0.25, 0, false)
      :?m[10] > 0
        AddSprite(m[1], m[2], T_RAST_ATK, 0.75, 0.75, 0, m[6] > 0)
      :?math.FloorToInt(m[7]) % 2 = 0
        AddSprite(m[1], m[2], T_RAST_A, 0.75, 0.75, 0, m[6] > 0)
      :
        AddSprite(m[1], m[2], T_RAST_B, 0.75, 0.75, 0, m[6] > 0)
    :?m[0] = 2
      z = 0.3 + 0.05 * math.Sin(time * 0.12 + i)
      ?!m[8]
        AddSprite(m[1], m[2], T_VIGIA_MORTO, 0.6, 0.2, 0, false)
      :?m[10] > 0
        AddSprite(m[1], m[2], T_VIGIA_ATK, 0.6, 0.6, z, m[6] > 0)
      :?math.FloorToInt(m[7]) % 2 = 0
        AddSprite(m[1], m[2], T_VIGIA_A, 0.6, 0.6, z, m[6] > 0)
      :
        AddSprite(m[1], m[2], T_VIGIA_B, 0.6, 0.6, z, m[6] > 0)
    :
      ?!m[8]
        AddSprite(m[1], m[2], T_COLOSSO_MORTO, 0.9, 0.26, 0, false)
      :?m[10] > 0
        AddSprite(m[1], m[2], T_COLOSSO_ATK, 0.9, 1.0, 0, m[6] > 0)
      :?math.FloorToInt(m[7]) % 2 = 0
        AddSprite(m[1], m[2], T_COLOSSO_A, 0.9, 1.0, 0, m[6] > 0)
      :
        AddSprite(m[1], m[2], T_COLOSSO_B, 0.9, 1.0, 0, m[6] > 0)
  for s : vis
    DrawSprite(s)

// Desenha uma textura sem escala, uma célula por pixel.
func Blit(tex, x0, y0)
  var tw = tex[0]
  var data = tex[2]
  var ci = 0
  var runc = 0
  var runx = 0
  for ty = 0 .. tex[1] - 1
    runc = 0
    for tx = 0 .. tw
      ?tx = tw
        ci = -1
      :
        ci = data[ty * tw + tx]
      ?ci ! runc
        ?runc > 0 & y0 + ty < VH
          draw.Bg(x0 + runx, y0 + ty, PALC[runc], tx - runx, 1)
        runc = ci
        runx = tx

func RenderWeapon()
  var bx = math.FloorToInt(W / 2 - 11 + math.Sin(passo) * 3)
  var by = math.FloorToInt(VH - 10 + math.Abs(math.Cos(passo)) * 1.5)
  ?clarao > 0
    by = by + 1
    Blit(T_CLARAO, bx + 6, by - 4)
  Blit(T_ARMA, bx, by)

// Controles de toque: só depois do primeiro toque, para não cobrir a tela
// de quem joga com teclado ou controle.
func RenderTouch()
  var sx = 0
  var sy = 0
  var achou = false
  for i = 0 .. 9
    ?touch.Down(i) & touch.StartX(i) < STICK_W & !OnButton(touch.StartX(i), touch.StartY(i))
      sx = touch.StartX(i)
      sy = touch.StartY(i)
      draw.Box(sx - 8, sy - 4, 17, 9, "#8090a0", -6)
      draw.Bg(sx + math.Clamp(touch.X(i) - sx, -8, 8) - 1, sy + math.Clamp(touch.Y(i) - sy, -4, 4), "#c8d4e0", 3, 1)
      achou = true
  ?!achou
    draw.Box(4, VH - 13, 17, 9, "#4a525c", -6)
    >`10,@VH - 9@,#6a737e,ANDAR
  ?Atirando()
    draw.Bg(FX, FY, "#5a1010", FW, FH)
  draw.Box(FX, FY, FW, FH, "#c05050", -1)
  >`@FX + 6@,@FY + 4@,#ff8080,ATIRAR
  draw.Box(SX, BY, BW, BH, "#707880", -1)
  ?mudo
    >`@SX + 2@,@BY + 1@,#6a737e,MUDO
  :
    >`@SX + 3@,@BY + 1@,#b0b8c0,SOM
  draw.Box(MX, BY, BW, BH, "#707880", -1)
  >`@MX + 3@,@BY + 1@,#b0b8c0,MAPA
  draw.Box(PX, BY, BW, BH, "#707880", -1)
  >`@PX + 2@,@BY + 1@,#b0b8c0,PAUSA

func Border(c)
  draw.Bg(0, 0, c, W, 1)
  draw.Bg(0, VH - 1, c, W, 1)
  draw.Bg(0, 0, c, 2, VH)
  draw.Bg(W - 2, 0, c, 2, VH)

var SETAS = ["→", "↘", "↓", "↙", "←", "↖", "↑", "↗"]

func RenderMap()
  var c = ""
  var t = 0
  var a = 0
  for y = 0 .. MH - 1
    for x = 0 .. MW - 1
      t = mapa[y * MW + x]
      ?t = 0
        c = "#121216"
      :?t = 4
        c = "#30c060"
      :
        c = WPAL[(t * NL + 5) * 2]
      draw.Bg(x + 1, y + 1, c, 1, 1)
  for it : itens
    ?it[3]
      ?it[0] = 1
        >`@math.FloorToInt(it[1]) + 1@,@math.FloorToInt(it[2]) + 1@,#ff5050,+
      :
        >`@math.FloorToInt(it[1]) + 1@,@math.FloorToInt(it[2]) + 1@,#f2d040,=
  for m : monstros
    ?m[8] & m[4]
      >`@math.FloorToInt(m[1]) + 1@,@math.FloorToInt(m[2]) + 1@,#ff3a1e,*
  a = math.RoundToInt(ang / (math.pi / 4)) % 8
  ?a < 0
    a = a + 8
  >`@math.FloorToInt(px) + 1@,@math.FloorToInt(py) + 1@,#ffffff,@SETAS[a]@

func RenderHud()
  var cor = "#50e070"
  var bar = math.FloorToInt(vida / 5)
  draw.Bg(0, VH, "#18181c", W, 4)
  draw.Bg(0, VH, "#3a3a46", W, 1)
  ?vida < 30
    cor = "#ff4040"
  :?vida < 60
    cor = "#f2d040"
  >`2,33,#aaaaaa,VIDA
  draw.Bg(7, 33, "#302020", 20, 1)
  ?bar > 0
    draw.Bg(7, 33, cor, bar, 1)
  >`28,33,@cor@,@vida@
  >`34,33,#aaaaaa,CARGA
  >`40,33,#f2d040,@carga@
  >`46,33,#aaaaaa,ABATES
  >`53,33,#ffffff,@mortos@/@monstros.Count()@
  >`61,33,#aaaaaa,FASE
  >`66,33,#ffffff,@nivel@ · @FASES[nivel - 1][0]@
  >`104,33,#888888,@time.FormatDigital(tempo)@
  ?msgT > 0
    >`2,34,#dddddd,@msg@
  ?melhor > 0
    >`92,34,#666666,recorde @time.FormatDigital(melhor)@

// ---------------------------------------------------------------- frame

?estado = 1 & (keyboard.Pressed("p") | gamepad.Pressed("start") | usouToque & touch.PressedIn(PX, BY, BW, BH))
  pausa = !pausa
  ?pausa
    VolumeMusica(0)
  :
    VolumeMusica(1)
?keyboard.Pressed("tab") | gamepad.Pressed("select") | usouToque & touch.PressedIn(MX, BY, BW, BH)
  verMapa = !verMapa
?keyboard.Pressed("m") | usouToque & touch.PressedIn(SX, BY, BW, BH)
  TrocaSom()

?estado = 1 & !pausa
  tempo++
  ReadInput()
  UpdatePlayer()
  UpdateMonsters()
  ?saiu
    ?nivel < FASES.Count()
      LoadLevel(nivel + 1)
      Toca(S_FASE, 0.5)
    :
      estado = 3
      ParaMusica()
      Toca(S_VITORIA, 0.5)
      ?melhor = 0 | tempo < melhor
        melhor = tempo
        storage.Set("melhor", melhor)
:?estado ! 1 & (keyboard.Pressed("enter") | keyboard.Pressed("space") | gamepad.Pressed("a") | gamepad.Pressed("start") | touch.Pressed())
  ?estado = 3
    tempo = 0
    LoadLevel(1)
  :
    LoadLevel(nivel)
  vida = 100
  carga = math.Max(carga, 30)
  estado = 1

?dorT > 0
  dorT--
?pegouT > 0
  pegouT--
?clarao > 0
  clarao--
?msgT > 0
  msgT--
?banner > 0
  banner--

RenderWalls()
RenderSprites()
?estado = 1
  RenderWeapon()
  >`@W / 2@,@HOR@,#ffffff,+
  ?usouToque
    RenderTouch()
?dorT > 0
  Border("#c01818")
:?pegouT > 0
  Border("#d0b020")
?verMapa
  RenderMap()
RenderHud()

?banner > 0 & estado = 1
  >c-10,-12,#ffd080,FASE @nivel@: @FASES[nivel - 1][0]@
?pausa
  >c-4,-2,#ffffff,PAUSA
?estado = 2
  draw.Bg(W / 2 - 18, 12, "#300808", 36, 5)
  >c-6,-4,#ff4040,VOCÊ MORREU
  >c-16,-2,#dddddd,Enter, ✕ ou toque: tentar de novo
?estado = 3
  draw.Bg(W / 2 - 20, 10, "#082010", 40, 8)
  >c-11,-6,#50ff90,VOCÊ ESCAPOU DA CRIPTA
  >c-9,-4,#ffffff,Tempo: @time.FormatDigital(tempo)@
  >c-9,-3,#ffffff,Recorde: @time.FormatDigital(melhor)@
  >c-16,-1,#dddddd,Enter, ✕ ou toque: jogar de novo
