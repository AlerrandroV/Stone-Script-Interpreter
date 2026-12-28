// Piano: toque, grave, guarde suas músicas em WAV e use-as nos seus jogos.
//
// Toque:   as teclas, com vários dedos; arraste para deslizar por elas.
// Teclado: Z S X D C V G B H N J M é a oitava de baixo e
//          Q 2 W 3 E R 5 T 6 Y 7 U I a de cima. Espaço grava, Enter ouve,
//          L abre as músicas, P copia o código, ← → mudam a oitava,
//          ↑ o timbre e ↓ o ritmo.
//
// Uma música sai daqui de dois jeitos:
//   WAV     o som exato do que você tocou. EXPORTAR o põe onde você quiser;
//           no projeto do jogo, use audio.Load("nome.wav").
//   código  um audio.Notes, que não precisa de arquivo. Cada item dura o mesmo
//           tempo, o ritmo: menor segue melhor o que você tocou, maior deixa o
//           código mais curto. RITMO toca a música como o código a faz.
config.title = "Piano"
config.width = 64
config.height = 22
config.fps = 60
config.border = false

var W = 64
var FPS = 60
var NOMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
var TIMBRES = ["chip", "lead", "bass", "pluck", "pad", "bell"]
var RITMOS = [5, 10, 15, 20, 25]   // centésimos de segundo
var BOTOES = ["GRAVAR", "OUVIR", "MÚSICAS", "OIT -", "OIT +", "TIMBRE", "RITMO"]
var DICAS = ["espaço", "enter", "L", "←", "→", "↑", "↓"]
var ATALHOS = ["space", "enter", "l", "left", "right", "up", "down"]
var LARGO = 9          // largura de um botão
var LETRAS = ["z", "s", "x", "d", "c", "v", "g", "b", "h", "n", "j", "m", "q", "2", "w", "3", "e", "r", "5", "t", "6", "y", "7", "u", "i"]
var TECLAS = 25        // duas oitavas e o dó seguinte
var KX = 2             // onde o teclado começa
var KY = 9
var ALTO = 13          // altura das teclas brancas
var PRETA = 8          // altura das pretas
var DURA = 2           // segundos que uma nota segura soa
var LIMITE = 60        // segundos por música, o máximo de audio.Notes

var oitava = 4         // a da tecla Z
var timbre = 0
var ritmo = 1
var colunas = []       // onde cada tecla fica
var pretas = []
var sons = []          // o som de cada tecla, feito aos poucos
var antes = []         // quais estavam apertadas no frame anterior
var agora = []
var gravando = false
var inicio = -1        // o frame da primeira nota
var ouvindo = -1       // o frame em que a música começou a tocar
var tocando            // o som que está tocando: a música ou o código dela
var acesas = []        // as teclas da música que está tocando
var aviso = "Toque as teclas. GRAVAR guarda o que você tocar."

// A música aberta: a última gravada ou escolhida.
var arquivo = ""       // o nome do WAV; vazio antes de salvar
var notas = []         // [nota, começo, fim] em frames; fim -1 é apertada
var tom = "chip"       // o timbre em que foi gravada
var musica             // o som
var codigo = ""

// As janelas são componentes da ui, por cima do teclado.
var janela             // a que está aberta, ou null
var fechou = -1        // o frame em que uma fechou: a tecla dela não vale aqui
var campo              // o nome que está sendo escrito
var recado             // o texto que explica o que falta
var confirma = ""      // o que o próximo toque no mesmo botão faz de verdade
var botoes = []        // da janela
var trocando = ""      // o WAV que está mudando de nome; vazio ao salvar
var lista              // as músicas do gerenciador
var nomes = []
var NL = ascii


asciiend

var Q = ascii
"
asciiend

func EhPreta(t)
  return string.Size(NOMES[t % 12]) = 2

func Nome(nota)
  return NOMES[nota % 12] + (nota / 12 - 1)

func Midi(t)
  return (oitava + 1) * 12 + t

// A tecla em uma posição da tela, ou -1.
func TeclaEm(x, y)
  ?y < KY | y >= KY + ALTO | x < KX | x >= KX + 60
    return -1
  ?y < KY + PRETA
    for t = 0 .. TECLAS - 1
      ?pretas[t] & x >= colunas[t] & x < colunas[t] + 3
        return t
  for t = 0 .. TECLAS - 1
    ?!pretas[t] & x >= colunas[t] & x < colunas[t] + 4
      return t
  return -1

func Som(t)
  ?sons[t] = null
    sons[t] = audio.Note(Midi(t), DURA, TIMBRES[timbre])
    sons[t].volume = 0.5
  return sons[t]

// Os sons mudam com a oitava e o timbre: os antigos param e saem.
func RefazSons()
  for t = 0 .. TECLAS - 1
    Solta(t)
    antes[t] = false
    sons[t] = null

func Aperta(t)
  Som(t).Stop()
  Som(t).Play()
  ?gravando
    ?inicio < 0
      inicio = time
    notas.Add([Midi(t), time - inicio, -1])

func Solta(t)
  ?sons[t] ! null
    sons[t].Stop()
  ?gravando
    for n : notas
      ?n[0] = Midi(t) & n[2] < 0
        n[2] = time - inicio

// ------------------------------------------------------------- a música

// Em que passo do ritmo um frame cai.
func Passo(frames)
  return math.RoundToInt(frames * 100.0 / FPS / RITMOS[ritmo])

func Tem(lista, valor)
  for v : lista
    ?string.Equals(v, valor)
      return true
  return false

// As notas de um passo como aparecem no código e como audio.Notes as recebe.
func Texto(item)
  ?Type(item) = "string"
    return Q + item + Q
  ?Type(item) = "int"
    return "0"
  var s = ""
  for nome : item
    ?string.Size(s) > 0
      s = s + ", "
    s = s + Q + nome + Q
  return "[" + s + "]"

// Da gravação ao código. Devolve a música que ele faz.
func Monta()
  var maximo = LIMITE * 100 / RITMOS[ritmo]
  var inicios = []     // por passo: as notas que começam nele
  var fins = []        // por passo: até onde elas vão
  var total = 0
  var a = 0
  var b = 0
  for i = 1 .. maximo
    inicios.Add([])
    fins.Add(0)
  for n : notas
    a = math.Min(Passo(n[1]), maximo - 1)
    b = math.Clamp(Passo(n[2]), a + 1, maximo)
    total = math.Max(total, b)
    fins[a] = math.Max(fins[a], b)
    ?inicios[a].Count() < 8 & !Tem(inicios[a], Nome(n[0]))
      inicios[a].Add(Nome(n[0]))

  // Cada passo é o que começa nele, "-" (a nota continua) ou 0 (silêncio).
  var passos = []
  var fim = 0
  var junta = total    // o maior passo em que todas as mudanças ainda cabem
  for i = 0 .. total - 1
    ?inicios[i].Count() > 0
      ?inicios[i].Count() = 1
        passos.Add(inicios[i][0])
      :
        passos.Add(inicios[i])
      fim = fins[i]
      junta = math.Gcd(junta, i)
    :?i < fim
      passos.Add("-")
    :
      passos.Add(0)
      ?i = fim
        junta = math.Gcd(junta, i)

  var texto = ""
  var itens = []
  for i = 0 .. total - 1
    ?i % junta = 0
      ?itens.Count() > 0
        ?itens.Count() % 8 = 0
          texto = texto + NL + "^ "
        texto = texto + ", "
      texto = texto + Texto(passos[i])
      itens.Add(passos[i])
  var segundos = RITMOS[ritmo] * junta / 100.0
  codigo = "// Feita no Piano do mindstone" + NL
  codigo = codigo + "var musica = audio.Notes([" + texto + "], " + segundos + ", " + Q + tom + Q + ")" + NL
  codigo = codigo + "?loc.begin" + NL + "  musica.Play()" + NL
  return audio.Notes(itens, segundos, tom)

// A gravação como foi tocada, com cada nota na hora dela.
func FazMusica()
  var feitos = []
  var partes = []
  for i = 0 .. 127
    feitos.Add(null)
  for n : notas
    ?feitos[n[0]] = null
      feitos[n[0]] = audio.Note(n[0], DURA, tom)
      feitos[n[0]].volume = 0.5
    partes.Add([feitos[n[0]], 1.0 * n[1] / FPS, 1.0 * math.Max(1, n[2] - n[1]) / FPS])
  return audio.Mix(partes)

// Como 0:07; um resto de segundo conta como um inteiro.
func Tempo(segundos)
  return time.FormatDigital(math.CeilToInt(segundos) * 30)

func ParaDeOuvir()
  ?ouvindo >= 0
    tocando.Stop()
  ouvindo = -1

func Ouve(som)
  ParaDeOuvir()
  tocando = som
  tocando.Play()
  ouvindo = time

// As teclas da música se acendem na hora em que ela as toca.
func Acende()
  var f = time - ouvindo
  ?f > tocando.length * FPS
    ouvindo = -1
    return
  for n : notas
    ?f >= n[1] & f < n[2] & n[0] >= Midi(0) & n[0] <= Midi(TECLAS - 1)
      acesas[n[0] - Midi(0)] = true

func Fecha_a_musica()
  ParaDeOuvir()
  arquivo = ""
  notas = []
  codigo = ""
  musica = null

// As notas ficam no storage, para o código continuar existindo, depois do
// timbre e da duração: "lead|0:01|60,0,15|64,15,30".
func GuardaNotas(nome)
  var partes = [tom, Tempo(musica.length)]
  for n : notas
    partes.Add("" + n[0] + "," + n[1] + "," + n[2])
  storage.Set("musica/" + nome, string.Join("|", partes))

// Um WAV pode não ter notas guardadas: então toca, mas não tem código.
func Abre(nome)
  Fecha_a_musica()
  arquivo = nome
  musica = audio.Load(nome)
  var partes = string.Split(storage.Get("musica/" + nome, ""), "|", true)
  ?partes.Count() < 3
    return
  tom = partes[0]
  var n
  for i = 2 .. partes.Count() - 1
    n = string.Split(partes[i], ",")
    notas.Add([int.Parse(n[0]), int.Parse(n[1]), int.Parse(n[2])])
  Monta()

func Copia()
  ?string.Size(codigo) = 0
    ?string.Size(arquivo) = 0
      return "Grave uma música primeiro."
    return "Esta música não tem as notas guardadas."
  ?sys.Copy(codigo)
    return "Copiado! Cole no script do seu jogo."
  return "Aqui não dá para copiar."

// ------------------------------------------------------------- janelas

func Poe(c, x, y, w, h)
  c.anchor = top_left
  c.dock = top_left
  c.x = x
  c.y = y
  c.w = w
  c.h = h
  janela.Add(c)
  return c

func Escreve(texto, x, y, w, cor)
  var t = Poe(ui.AddText(texto), x, y, w, 1)
  t.color = cor
  return t

func PoeBotao(texto, x, y, w, cor, funcao)
  var b = Poe(ui.AddButton(), x, y, w, 3)
  b.text = texto
  b.bg = #14141f
  b.tcolor = cor
  b.bcolor = cor
  b.hcolor = #ffffff
  b.SetPressed(funcao)
  botoes.Add(b)

func AbreJanela(titulo, w, h)
  FechaJanela()
  janela = ui.AddPanel()
  janela.anchor = top_center
  janela.dock = top_center
  janela.w = w
  janela.h = h
  janela.style = 3
  janela.color = #ffd75f
  janela.bg = #14141f
  Escreve(titulo, 2, 1, w - 8, #ffd75f)

func FechaJanela()
  ?janela ! null
    janela.Recycle()
    fechou = time
  janela = null
  campo = null
  lista = null
  confirma = ""
  botoes = []

// O primeiro toque avisa; o segundo, no mesmo botão, faz.
func Confirma(botao, pergunta)
  ?string.Equals(confirma, botao)
    confirma = ""
    return true
  confirma = botao
  recado.text = pergunta
  recado.color = #ff8787
  return false

func Recado(texto)
  confirma = ""
  recado.text = texto
  recado.color = #a8b8c8

// O modal que pergunta o nome: de uma gravação nova ou, com um nome, para
// trocar o de uma que já existe.
func PerguntaNome(atual)
  trocando = atual
  var titulo = "Salvar gravação"
  var sugestao = ""
  ?string.Size(atual) > 0
    titulo = "Mudar o nome"
    sugestao = string.Sub(atual, 0, string.Size(atual) - 4)
  :
    // O primeiro número livre.
    var usados = audio.Files()
    var i = 1
    for volta = 0 .. usados.Count()
      ?Tem(usados, "musica-" + i + ".wav")
        i++
    sugestao = "musica-" + i
  AbreJanela(titulo, 54, 13)
  Escreve("Nome", 2, 4, 5, #c8c8d0)
  campo = Poe(ui.AddInput(), 7, 3, 39, 3)
  campo.text = sugestao
  campo.limit = 40
  campo.SetSubmitted(Salva)
  campo.SetChanged(NomeMudou)
  Escreve(".wav", 47, 4, 4, #c8c8d0)
  recado = Escreve("", 2, 7, 50, #a8b8c8)
  Recado(Tempo(musica.length) + "  ·  timbre " + tom)
  PoeBotao("OUVIR", 2, 9, 14, #a8e08a, OuveDaJanela)
  ?string.Size(atual) > 0
    PoeBotao("CANCELAR", 17, 9, 16, #7fa8c8, AbreMusicas)
  :
    PoeBotao("DESCARTAR", 17, 9, 16, #ff8787, Descarta)
  PoeBotao("SALVAR", 34, 9, 17, #ffd75f, Salva)
  // Num celular o teclado cobriria metade do jogo: só abre com um toque.
  ?!sys.isMobile
    campo.focused = true

func NomeMudou()
  Recado("")

func OuveDaJanela()
  ?ouvindo >= 0
    ParaDeOuvir()
  :
    Ouve(musica)

func Descarta()
  ?!Confirma("descartar", "A gravação vai ser perdida. Toque de novo para descartar.")
    return
  Fecha_a_musica()
  FechaJanela()
  aviso = "Gravação descartada."

// O nome escrito, sem espaços nas pontas nem o .wav; vazio se não serve.
func NomeEscrito()
  var nome = campo.text
  for volta = 1 .. 40
    ?string.Size(nome) > 0
      ?string.Equals(string.Sub(nome, 0, 1), " ")
        nome = string.Sub(nome, 1)
    ?string.Size(nome) > 0
      ?string.Equals(string.Sub(nome, string.Size(nome) - 1), " ")
        nome = string.Sub(nome, 0, string.Size(nome) - 1)
  var fim = string.Size(nome) - 4
  ?fim >= 0
    ?string.Equals(string.ToLower(string.Sub(nome, fim)), ".wav")
      nome = string.Sub(nome, 0, fim)
  ?string.Size(nome) = 0
    return ""
  ?string.Equals(string.Sub(nome, 0, 1), ".")
    return ""
  for ruim : ["/", "\", ":"]
    ?string.IndexOf(nome, ruim) >= 0
      return ""
  return nome

func Salva()
  var nome = NomeEscrito()
  ?string.Size(nome) = 0
    Recado("Escreva um nome que não comece com ponto, sem / \ :")
    recado.color = #ff8787
    return
  nome = nome + ".wav"
  var existe = Tem(audio.Files(), nome)
  ?string.Size(trocando) > 0
    ?string.Equals(nome, trocando)
      AbreMusicas()
      return
    ?existe | !audio.Rename(trocando, nome)
      Recado("Já existe uma música com esse nome.")
      recado.color = #ff8787
      return
    ?notas.Count() > 0
      GuardaNotas(nome)
    storage.Delete("musica/" + trocando)
    arquivo = nome
    AbreMusicas()
    return
  ?existe
    ?!Confirma(nome, "Esse nome já existe. Salve de novo para substituir.")
      return
  musica.Save(nome)
  GuardaNotas(nome)
  arquivo = nome
  FechaJanela()
  aviso = "Salva em MÚSICAS: " + nome

// O gerenciador.
func AbreMusicas()
  AbreJanela("Minhas músicas", 62, 21)
  PoeBotao("X", 56, 0, 5, #7fa8c8, FechaMusicas)
  nomes = audio.Files()
  recado = Escreve("", 2, 16, 58, #a8b8c8)
  ?nomes.Count() = 0
    Recado("Nenhuma música ainda: feche aqui e toque em GRAVAR.")
    return
  var linhas = []
  var escolhida = 0
  var partes
  var nome = ""
  for i = 0 .. nomes.Count() - 1
    partes = string.Split(storage.Get("musica/" + nomes[i], ""), "|")
    nome = nomes[i]
    ?string.Size(nome) > 45
      nome = string.Sub(nome, 0, 44) + "…"
    for volta = string.Size(nome) .. 46
      nome = nome + " "
    ?partes.Count() < 3
      partes = ["", Tempo(audio.Load(nomes[i]).length)]
    linhas.Add("[raw=47]" + nome + partes[1] + "  " + partes[0])
    ?string.Equals(nomes[i], arquivo)
      escolhida = i
  lista = Poe(ui.AddList(), 2, 3, 58, 12)
  lista.items = linhas
  lista.SetChanged(Escolhe)
  PoeBotao("OUVIR", 1, 17, 12, #a8e08a, OuveDaJanela)
  PoeBotao("RENOMEAR", 13, 17, 12, #7fa8c8, Renomeia)
  PoeBotao("CÓDIGO", 25, 17, 12, #7fa8c8, CopiaDaLista)
  PoeBotao("EXPORTAR", 37, 17, 12, #ffd75f, Exporta)
  PoeBotao("APAGAR", 49, 17, 12, #ff8787, Apaga)
  Escolhe(lista, escolhida)

func FechaMusicas()
  FechaJanela()

func Escolhe(l, i)
  l.selected = i
  ?!string.Equals(nomes[i], arquivo) | musica = null
    Abre(nomes[i])
  Recado("")

func Renomeia()
  PerguntaNome(arquivo)

func CopiaDaLista()
  Recado(Copia())

func Exporta()
  ?musica.Export(arquivo)
    Recado("Escolha onde salvar. No jogo, abra com audio.Load.")
  :
    Recado("Aqui não há uma tela para escolher onde salvar.")

func Apaga()
  ?!Confirma(arquivo, "Apagar " + arquivo + "? Toque de novo para apagar.")
    return
  audio.Delete(arquivo)
  storage.Delete("musica/" + arquivo)
  Fecha_a_musica()
  AbreMusicas()

// ------------------------------------------------------------- comandos

func ParaDeGravar()
  gravando = false
  for n : notas
    ?n[2] < 0
      n[2] = time - inicio
  ?notas.Count() = 0
    aviso = "Nada foi gravado."
    return
  Monta()
  musica = FazMusica()
  aviso = ""
  PerguntaNome("")

func Botao(n)
  // Qualquer botão termina a gravação, e só isso.
  ?gravando
    ParaDeGravar()
    return
  ?n = 1 & ouvindo >= 0
    ParaDeOuvir()
    return
  ParaDeOuvir()
  ?n = 0
    Fecha_a_musica()
    tom = TIMBRES[timbre]
    gravando = true
    inicio = -1
    aviso = "Gravando: começa na primeira nota."
  :?n = 1
    ?musica = null
      aviso = "Grave uma música primeiro."
      return
    Ouve(musica)
  :?n = 2
    AbreMusicas()
  :?n = 3 & oitava > 0
    RefazSons()
    oitava--
  :?n = 4 & oitava < 6
    RefazSons()
    oitava++
  :?n = 5
    RefazSons()
    timbre = (timbre + 1) % TIMBRES.Count()
  :?n = 6
    ritmo = (ritmo + 1) % RITMOS.Count()
    ?notas.Count() > 0
      Ouve(Monta())
      aviso = "É assim que o código soa neste ritmo."

func Desenha()
  // Os prints ficam por cima da ui: com uma janela aberta, só as teclas.
  var livre = janela = null
  var cor = ""
  ?livre
    for i = 0 .. BOTOES.Count() - 1
      cor = "#7fa8c8"
      ?i = 0 & gravando
        cor = "#ff5f5f"
      ?i = 1 & ouvindo >= 0
        cor = "#a8e08a"
      draw.Box(i * LARGO, 0, LARGO, 4, cor, 1)
      >`@i * LARGO + (LARGO - string.Size(BOTOES[i])) / 2@,1,@cor@,@BOTOES[i]@
      >`@i * LARGO + (LARGO - string.Size(DICAS[i])) / 2@,2,#667080,@DICAS[i]@
    >`2,4,#c8c8d0,@Nome(Midi(0))@ a @Nome(Midi(TECLAS - 1))@   timbre @TIMBRES[timbre]@   ritmo @RITMOS[ritmo] / 100.0@ s
    ?gravando & inicio >= 0
      >`52,4,#ff5f5f,● @Tempo((time - inicio) / FPS)@
    >`2,5,#ffd75f,@aviso@
    ?!audio.available
      >`2,6,#ff8787,sem saída de som
    ?string.Size(arquivo) > 0
      >`2,7,#8ab4d8,♪ @arquivo@  @Tempo(musica.length)@

  for t = 0 .. TECLAS - 1
    ?!pretas[t]
      cor = "#d8d8e0"
      ?!livre
        cor = "#3c3c46"
      ?agora[t] | acesas[t]
        cor = "#ffd75f"
      draw.Bg(colunas[t], KY, cor, 3, ALTO)
      ?livre
        >`@colunas[t] + 1@,@KY + ALTO - 3@,#303040,@string.ToUpper(LETRAS[t])@
        >`@colunas[t] + 1@,@KY + ALTO - 2@,#808090,@NOMES[t % 12]@
  for t = 0 .. TECLAS - 1
    ?pretas[t]
      cor = "#202030"
      ?agora[t] | acesas[t]
        cor = "#c89020"
      draw.Bg(colunas[t], KY, cor, 3, PRETA)
      ?livre
        >`@colunas[t] + 1@,@KY + PRETA - 2@,#c8c8d8,@string.ToUpper(LETRAS[t])@

// ---------------------------------------------------------------- frame

?loc.begin
  var branca = 0
  for t = 0 .. TECLAS - 1
    pretas.Add(EhPreta(t))
    ?pretas[t]
      colunas.Add(KX + branca * 4 - 2)
    :
      colunas.Add(KX + branca * 4)
      branca++
    sons.Add(null)
    antes.Add(false)
    agora.Add(false)
    acesas.Add(false)

// A tecla que fechou uma janela, neste frame, não vale para o piano.
var tocavel = false
tocavel = janela = null & fechou ! time
?tocavel
  // Os botões, com o dedo, o mouse ou o teclado.
  for i = 0 .. BOTOES.Count() - 1
    ?janela = null
      ?touch.PressedIn(i * LARGO, 0, LARGO, 4) | keyboard.Pressed(ATALHOS[i])
        Botao(i)
  ?keyboard.Pressed("p") & !gravando & janela = null
    aviso = Copia()
:?janela ! null & !ui.typing & fechou ! time
  ?keyboard.Pressed("enter") & lista ! null
    OuveDaJanela()
  :?keyboard.Pressed("enter") & campo ! null
    Salva()
  :?keyboard.Pressed("l") & campo = null
    FechaJanela()
  :?lista ! null
    ?keyboard.Pressed("up") & lista.selected > 0
      Escolhe(lista, lista.selected - 1)
    :?keyboard.Pressed("down") & lista.selected < nomes.Count() - 1
      Escolhe(lista, lista.selected + 1)
tocavel = janela = null & fechou ! time

// Pressed também: um toque rápido pode descer e subir no mesmo frame.
for t = 0 .. TECLAS - 1
  agora[t] = tocavel & (keyboard.Down(LETRAS[t]) | keyboard.Pressed(LETRAS[t]))
  acesas[t] = false
var tecla = -1
?tocavel
  for i = 0 .. 9
    ?touch.Down(i) | touch.Pressed(i)
      tecla = TeclaEm(touch.X(i), touch.Y(i))
      ?tecla >= 0
        agora[tecla] = true
for t = 0 .. TECLAS - 1
  ?agora[t] & !antes[t]
    Aperta(t)
  :?!agora[t] & antes[t]
    Solta(t)
  antes[t] = agora[t]

// Um som por frame, para a primeira vez de cada tecla não atrasar.
?time < TECLAS
  Som(time)
?gravando & inicio >= 0 & time - inicio >= LIMITE * FPS
  ParaDeGravar()
?ouvindo >= 0
  Acende()
Desenha()
