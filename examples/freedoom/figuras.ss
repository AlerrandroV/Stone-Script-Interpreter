// As figuras do jogo, desenhadas à mão para ele. Cada letra é um quadrado de uma
// cor, e "." deixa ver o que está atrás.
var LETRAS = ".kwWgGrRpPcsSbBdoOyfnNtTzem"
var CORES = [[0, 0, 0], [22, 20, 24], [214, 208, 190], [255, 255, 255],
  [48, 112, 44], [104, 190, 80], [150, 24, 24], [255, 56, 36],
  [176, 66, 92], [255, 140, 160], [80, 224, 255], [96, 104, 118],
  [166, 176, 192], [104, 66, 32], [176, 118, 58], [62, 40, 22],
  [236, 120, 24], [255, 232, 150], [250, 204, 60], [226, 164, 120],
  [54, 60, 80], [100, 112, 146], [86, 96, 62], [134, 146, 92],
  [60, 96, 255], [255, 92, 110], [120, 44, 140]]

// [colunas, linhas, a cor de cada letra, largura e altura no mapa].
func Faz(largura, altura, linhas)
  var cores = []
  for l : linhas
    for i = 0 .. string.Size(l) - 1
      cores.Add(string.IndexOf(LETRAS, string.Sub(l, i, 1)))
  return [string.Size(linhas[0]), linhas.Count(), cores, largura, altura]

// ---------------------------------------------------------------- monstros
// De cada um: um passo, o outro, o ataque e o corpo no chão.

var SOLDADO = [Faz(44, 56, [
  "....tttt....",
  "...ttttttt..",
  "...fkffkf...",
  "....ffff....",
  "...RRRRRR...",
  "..ffRRRRff..",
  ".ffffffffff.",
  ".ff.ffff.ff.",
  ".ffSSSSSSSSk",
  "....TTTT....",
  "...TTTTTT...",
  "...TT..TT...",
  "...TT..TT...",
  "..kkk..kkk.."]), Faz(44, 56, [
  "....tttt....",
  "...ttttttt..",
  "...fkffkf...",
  "....ffff....",
  "...RRRRRR...",
  "..ffRRRRff..",
  ".ffffffffff.",
  ".ff.ffff.ff.",
  ".ffSSSSSSSSk",
  "....TTTT....",
  "...TTTTTT...",
  "....TTTT....",
  "....T.TT....",
  "...kk.kkk..."]), Faz(44, 56, [
  "....tttt....",
  "...ttttttt..",
  "...fkffkf...",
  "....ffff....",
  "...RRRRRR...",
  "..ffRRRRff..",
  ".ffffyyffff.",
  ".fffyWWyfff.",
  "..ffyWWyff..",
  "....TyyT....",
  "...TTTTTT...",
  "...TT..TT...",
  "...TT..TT...",
  "..kkk..kkk.."]), Faz(56, 16, [
  "..............",
  "....rrRRr.....",
  "fffffRrffTTTkk",
  "rffrrrrrTTTTkk"])]

var SARGENTO = [Faz(46, 56, [
  "....RRRR....",
  "...RRRRRR...",
  "...fkffkf...",
  "...nffffn...",
  "..NNNNNNNN..",
  ".NNnNRRNnNN.",
  ".NN.NNNN.NN.",
  ".NN.NNNN.NN.",
  ".ffkSSSSSSSS",
  "....nnnn....",
  "...NNNNNN...",
  "...NN..NN...",
  "...nn..nn...",
  "..kkk..kkk.."]), Faz(46, 56, [
  "....RRRR....",
  "...RRRRRR...",
  "...fkffkf...",
  "...nffffn...",
  "..NNNNNNNN..",
  ".NNnNRRNnNN.",
  ".NN.NNNN.NN.",
  ".NN.NNNN.NN.",
  ".ffkSSSSSSSS",
  "....nnnn....",
  "...NNNNNN...",
  "....NNNN....",
  "....n.nn....",
  "...kk.kkk..."]), Faz(46, 56, [
  "....RRRR....",
  "...RRRRRR...",
  "...fkffkf...",
  "...nffffn...",
  "..NNNNNNNN..",
  ".NNnoyyonNN.",
  ".NNoyWWyoNN.",
  "..fyWWWWyf..",
  "..foyWWyof..",
  "....oyyo....",
  "...NNNNNN...",
  "...NN..NN...",
  "...nn..nn...",
  "..kkk..kkk.."]), Faz(56, 16, [
  "..............",
  "....rrNNr.....",
  "RffNNNNNNNNnkk",
  "RffrrrNNrrNNkk"])]

var DIABRETE = [Faz(52, 58, [
  "..R..RRRR..R..",
  "..RRRRRRRRRR..",
  "....bBBBBb....",
  "....ByBByB....",
  "....BBkkBB....",
  "..bb.BkkB.bb..",
  ".bBbBBBBBBbBb.",
  ".bb.ByyyyB.bb.",
  ".b..BBBBBB..b.",
  ".w..ByyyyB..w.",
  ".w..BBBBBB..w.",
  "....bByyBb....",
  "....bb..bb....",
  "...bb....bb...",
  "..ww......ww.."]), Faz(52, 58, [
  "..R..RRRR..R..",
  "..RRRRRRRRRR..",
  "....bBBBBb....",
  "....ByBByB....",
  "....BBkkBB....",
  "..bb.BkkB.bb..",
  ".bBbBBBBBBbBb.",
  ".bb.ByyyyB.bb.",
  ".b..BBBBBB..b.",
  "w...ByyyyB...w",
  "w...BBBBBB...w",
  "....bByyBb....",
  ".....bb.bb....",
  ".....bb..bb...",
  "....ww...ww..."]), Faz(52, 58, [
  ".oo.........oo",
  "oyyoRRRRRR.oyy",
  "oyyRRRRRRRRoyy",
  ".ob.bBBBBb.bo.",
  ".bb.ByBByB.bb.",
  ".bb.BkkkkB.bb.",
  "..bbBkwwkBbb..",
  "...bBkkkkBb...",
  "....ByyyyB....",
  "....BBBBBB....",
  "....ByyyyB....",
  "....bBBBBb....",
  "....bb..bb....",
  "...bb....bb...",
  "..ww......ww.."]), Faz(56, 16, [
  "..............",
  "...RR.bBb.....",
  "wbRRRbBBBBbbw.",
  "rrbrrrBBrrrbbw"])]

var DEMONIO = [Faz(62, 56, [
  "....pPPPPPPp....",
  "...PPPPPPPPPP...",
  "..PPykPPPPkyPP..",
  "..PPPPPPPPPPPP..",
  "..PkkkkkkkkkkP..",
  "..PkwkwkwkwkwP..",
  "..PkrrrrrrrrkP..",
  "..PwkwkwkwkwkP..",
  ".pPPPPPPPPPPPPp.",
  ".pPPpPPPPPPpPPp.",
  ".pPPpPPPPPPpPPp.",
  "..pPPPPPPPPPPp..",
  "..PPP......PPP..",
  "..www......www.."]), Faz(62, 56, [
  "................",
  "....pPPPPPPp....",
  "...PPPPPPPPPP...",
  "..PPykPPPPkyPP..",
  "..PPPPPPPPPPPP..",
  "..PkkkkkkkkkkP..",
  "..PkwkwkwkwkwP..",
  "..PkrrrrrrrrkP..",
  "..PwkwkwkwkwkP..",
  ".pPPPPPPPPPPPPp.",
  ".pPPpPPPPPPpPPp.",
  "..pPPPPPPPPPPp..",
  "...PPP....PPP...",
  "...www....www..."]), Faz(62, 56, [
  "...pPPPPPPPPp...",
  "..PPykPPPPkyPP..",
  ".PPPPPPPPPPPPPP.",
  ".PkkkkkkkkkkkkP.",
  ".PkwkwkwkwkwkwP.",
  ".PkkrrrrrrrrkkP.",
  ".PkrreeeeeerrkP.",
  ".PkrreeeeeerrkP.",
  ".PkkrrrrrrrrkkP.",
  ".PwkwkwkwkwkwkP.",
  ".pPPPPPPPPPPPPp.",
  "..pPPPPPPPPPPp..",
  "..PPP......PPP..",
  "..www......www.."]), Faz(64, 16, [
  "................",
  "....PPrrPP......",
  "..PPPPPrrPPPPw..",
  "rrPPrrrrrrrPPrrw"])]

// ---------------------------------------------------------------- tiros

var BOLA = [Faz(18, 18, [".oo.", "oyWo", "oWyo", ".oo."]), Faz(18, 18, [".yy.", "yWWy", "yWWy", ".yy."])]
var EXPLODE = [Faz(30, 30, [".oyo.", "oyWyo", "yWWWy", "oyWyo", ".oyo."]), Faz(44, 44, ["..oyo..", ".oyWyo.", "oyW.Wyo", "yW...Wy", "oyW.Wyo", ".oyWyo.", "..oyo.."]),
  Faz(48, 48, ["o.r.r.o", ".r...r.", "r.....r", ".......", "r.....r", ".r...r.", "o.r.r.o"])]
var SANGUE = [Faz(14, 14, [".R.", "RRR", ".R."]), Faz(18, 18, ["R.R.", ".RR.", "RR.R", ".R.."]), Faz(20, 20, ["....", "r..r", ".r..", "r.r."])]
var FUMACA = [Faz(8, 8, ["yW", "Wy"]), Faz(12, 12, [".S.", "SwS", ".S."]), Faz(16, 16, ["s.s", ".s.", "s.s"])]

// ---------------------------------------------------------------- cenário

var BARRIL = Faz(24, 34, [".ssss.", "sSSSSs", "nsssns", "sGGGGs", "sGkkGs", "sGGGGs", "nssssn", ".nnnn."])
var ESTOURO = [Faz(36, 40, ["..yy..", ".yWWy.", "oWWWWo", "oyWWyo", ".oyyo.", "..oo.."]), Faz(64, 60, ["..oyyo..", ".oyWWyo.", "oyWWWWyo", "yWWWWWWy", "oyWWWWyo", ".royyor.", "..rror.."]),
  Faz(80, 72, [".r.oo.r.", "roo..oor", "o..yy..o", "o.y..y.o", "r..yy..r", ".ro..or.", "..r.r..."]), Faz(80, 72, ["r......r", "..n..n..", ".n....n.", "...n....", ".n...n..", "r..n...r"])]
var LUMINARIA = Faz(18, 48, [".ss.", "sSSs", "yWWy", "yWWy", "yWWy", "yWWy", "sSSs", "ssss"])
var TRONCO = Faz(44, 66, ["b......b.", ".b..b.b..", "..bbb....", "...bb..b.", "...bBbb..", "...bBb...", "...bBb...", "...bBb...", "..bbBbb..", ".bb.b.bb."])
var ARVORE = Faz(110, 124, ["..b.....b....", "b..b...b...b.", ".b..b.b...b..", "..bb..b..b...", "....b.bbb..b.", ".....bb...b..", "..b..bbbbb...", "...bbbB......", ".....bBb.....", ".....bBb.....", ".....bBb.....", ".....bBb.....", "....bbBbb....", "...bb.b.bb..."])
var ARBUSTO = Faz(60, 68, ["...gGGg...", ".gGGGGGGg.", "gGGgGGGGGg", "gGGGGgGGGg", ".gGGGGGGg.", "...gbBg...", "....bB....", "....bB....", "...bbBb...", "..bb.bbb.."])
var POSTE = Faz(26, 128, [".ss.", "sSSs", ".sS.", "sSSs", ".sS.", "sSSs", ".sS.", "sccs", "sccs", "sSSs", ".sS.", "ssss"])
var PENDURADO = Faz(34, 68, ["...s...", "...s...", "...s...", "..fff..", "..fkf..", ".rRRRr.", "f.RrR.f", "f.ttt.f", "..t.t..", "..r.r..", "..r.r.."])
var EMPALADO = Faz(28, 64, ["..w..", ".fff.", ".fkf.", "..r..", "rRRRr", "f.R.f", "f.r.f", ".ttt.", ".t.t.", "..w..", "..w..", ".rrr."])
var CORPO = Faz(54, 14, [".............", "...ttrrt.....", "ffftttttssskk", "rrfrrrrrrsskk"])
var RESTOS = Faz(50, 12, ["...........", "..rRr.wr...", "rrRrrrrRrrr"])

// ---------------------------------------------------------------- itens

var PENTE = Faz(12, 16, [".yy.", "kyyk", "kyyk", "kkkk"])
var BALAS = Faz(28, 16, ["ttttttt", "tyyyyyt", "tTTTTTt", "ttttttt"])
var CARTUCHOS = Faz(18, 14, ["R.R.R", "R.R.R", "y.y.y"])
var CAIXA = Faz(34, 16, ["RRRRRRRR", "RyRyRyRR", "RRRRRRRR", "rrrrrrrr"])
var CURATIVO = Faz(20, 14, ["WWWWW", "WWRWW", "WRRRW", "WWRWW"])
var KIT = Faz(32, 22, ["..sss...", "WWWWWWWW", "WWWRRWWW", "WWRRRRWW", "WWWRRWWW", "wwwwwwww"])
var FRASCO = Faz(14, 20, [".ss.", ".cc.", "cccc", "cWcc", "cccc"])
var ELMO = Faz(18, 18, [".GGG.", "GGGGG", "GkkkG", "gG.Gg"])
var COLETE = Faz(36, 30, ["GG....GG", "GGGggGGG", ".GGGGGG.", ".GgGGgG.", ".GGGGGG.", "..gggg.."])
var FURIA = Faz(30, 22, ["kkkkkkk", "kRRRRRk", "kRWRWRk", "kRRRRRk", "kkkkkkk"])
var ESCOPETA = Faz(54, 14, ["sSSSSSSSS....", "....bbb.kBBBb", ".........k.bb"])
var SERRA = Faz(54, 20, ["SSSSSSSS.nnn.", "wSwSwSwSnRRRn", "SSSSSSSSnRRRn", "........nnnnn"])
var CHAVE = Faz(18, 24, ["zzzz", "zWWz", "zzzz", "zccz", "zzzz"])

// ---------------------------------------------------------------- armas, no tamanho da tela

var M_PUNHO = [Faz(0, 0, [
  "....bbbbbb......",
  "..bbffffffbb....",
  ".bffbffbffbfb...",
  ".bffbffbffbffb..",
  ".bffffffffffffb.",
  "..bfffffffffffb.",
  "...bbffffffffffb"]), Faz(0, 0, [
  "....bbbbbbbb....",
  "..bbffffffffbb..",
  ".bfffbfffbfffbb.",
  "bfffbfffbfffbffb",
  "bfffbfffbfffbffb",
  "bffffffffffffffb",
  "bffffffffffffffb",
  ".bffffffffffffb.",
  "..bffffffffffb..",
  "...bffffffffb...",
  "...bffffffffb..."])]
var M_PISTOLA = [Faz(0, 0, [
  ".......kkkk.......",
  "......kSSSSk......",
  "......kSkkSk......",
  "......kSSSSk......",
  "......kssssk......",
  ".....kkssssskk....",
  "...kkfkssssfkk....",
  "..kfffkkkkkkfffk..",
  ".kffffffffffffffk."]), Faz(0, 0, [
  "......kkkkkk......",
  "......kSSSSk......",
  "......kSkkSk......",
  "......kSSSSk......",
  ".....kSSSSSSk.....",
  "......kssssk......",
  ".....kkssssskk....",
  "...kkfkssssfkk....",
  "..kfffkkkkkkfffk..",
  ".kffffffffffffffk."])]
var M_ESCOPETA = [Faz(0, 0, [
  ".........kkkk.........",
  "........kSkkSk........",
  "........kSkkSk........",
  "........kSSSSk........",
  ".......kSsSSsSk.......",
  ".......kSsSSsSk.......",
  ".......kbBBBBbk.......",
  "......kbBBBBBBbk......",
  ".....kkbBBBBBBbkk.....",
  "....kffkSssssSkffk....",
  "...kfffkSssssSkfffk..."]), Faz(0, 0, [
  ".........kkkk.........",
  "........kSkkSk........",
  "........kSSSSk........",
  ".......kSsSSsSk.......",
  ".......kSsSSsSk.......",
  ".......kSsSSsSk.......",
  ".....kkkSsSSsSk.......",
  "....kffkbBBBBbk.......",
  "...kffbBBBBBBBbk......",
  "...kfffbBBBBBBbkkk....",
  "....kffkSssssSkfffk..."])]
var M_SERRA = [Faz(0, 0, [
  "..........wSw.........",
  ".........wSSSw........",
  ".........SSsSS........",
  "........wSSsSSw.......",
  ".........SSsSS........",
  "........wSSsSSw.......",
  ".........SSsSS........",
  ".......nnnnnnnnn......",
  "......nRRRRRRRRRn.....",
  "....kknRRyyyyyRRnkk...",
  "...kffnRRRRRRRRRnffk..",
  "..kfffnnnnnnnnnnnfffk."]), Faz(0, 0, [
  "..........SwS.........",
  ".........SSSSS........",
  "........wSSsSSw.......",
  ".........SSsSS........",
  "........wSSsSSw.......",
  ".........SSsSS........",
  "........wSSsSSw.......",
  ".......nnnnnnnnn......",
  "......nRRRRRRRRRn.....",
  "....kknRRyyyyyRRnkk...",
  "...kffnRRRRRRRRRnffk..",
  "..kfffnnnnnnnnnnnfffk."])]
var M_CLARAO = Faz(0, 0, [
  "....oo....",
  "..oyyyyo..",
  ".oyWWWWyo.",
  "..yWWWWy..",
  "...oyyo..."])
