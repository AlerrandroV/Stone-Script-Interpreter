// Piano: toque, grave e copie a música como código para o seu jogo.
//
// Toque:   as teclas, com vários dedos; arraste para deslizar por elas.
// Teclado: Z S X D C V G B H N J M é a oitava de baixo e
//          Q 2 W 3 E R 5 T 6 Y 7 U I a de cima. Espaço grava, Enter ouve,
//          P copia, L limpa, ← → mudam a oitava, ↑ o timbre e ↓ o ritmo.
//
// OUVIR toca exatamente o código que COPIAR leva: audio.Notes, em que cada
// item dura o mesmo tempo e "-" segura a nota anterior. O ritmo é esse tempo:
// menor segue melhor o que você tocou, maior deixa o código mais curto.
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
var BOTOES = ["GRAVAR", "OUVIR", "COPIAR", "LIMPAR", "OIT -", "OIT +", "TIMBRE", "RITMO"]
var DICAS = ["espaço", "enter", "P", "L", "←", "→", "↑", "↓"]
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
var notas = []         // [nota, começo, fim] em frames; fim -1 é apertada
var ouvindo = -1       // o frame em que a música começou a tocar
var musica
var itens = []         // o que audio.Notes recebe
var segundos = 0.1     // e quanto dura cada item
var codigo = ""
var acesas = []        // as teclas da música que está tocando
var aviso = "Toque as teclas. GRAVAR guarda o que você tocar."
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
  for n : notas
    ?n[0] = Midi(t) & n[2] < 0
      n[2] = time - inicio

func ParaDeGravar()
  gravando = false
  for n : notas
    ?n[2] < 0
      n[2] = time - inicio
  ?notas.Count() = 0
    aviso = "Nada foi gravado."
  :
    Monta()
    aviso = "Gravado: OUVIR toca, COPIAR leva o código."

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

// Da gravação ao código e à música que ele faz.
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
  itens = []
  for i = 0 .. total - 1
    ?i % junta = 0
      ?itens.Count() > 0
        ?itens.Count() % 8 = 0
          texto = texto + NL + "^ "
        texto = texto + ", "
      texto = texto + Texto(passos[i])
      itens.Add(passos[i])
  segundos = RITMOS[ritmo] * junta / 100.0
  codigo = "// Feita no Piano do mindstone" + NL
  codigo = codigo + "var musica = audio.Notes([" + texto + "], " + segundos + ", " + Q + TIMBRES[timbre] + Q + ")" + NL
  codigo = codigo + "?loc.begin" + NL + "  musica.Play()" + NL
  musica = audio.Notes(itens, segundos, TIMBRES[timbre])

func ParaDeOuvir()
  ?ouvindo >= 0
    musica.Stop()
  ouvindo = -1

// O que a música toca agora acende as teclas dela.
func Acende()
  var i = math.FloorToInt((time - ouvindo) / (segundos * FPS))
  ?i >= itens.Count()
    ouvindo = -1
    return
  for volta = 0 .. i
    ?Texto(itens[i]) = Q + "-" + Q
      i--
  for t = 0 .. TECLAS - 1
    ?Type(itens[i]) = "string"
      acesas[t] = string.Equals(itens[i], Nome(Midi(t)))
    :?Type(itens[i]) = "int"
      acesas[t] = false
    :
      acesas[t] = Tem(itens[i], Nome(Midi(t)))

func Botao(n)
  ?n = 0
    ParaDeOuvir()
    ?gravando
      ParaDeGravar()
    :
      gravando = true
      inicio = -1
      notas = []
      aviso = "Gravando: começa na primeira nota."
    return
  ?gravando
    ParaDeGravar()
  ?n = 1 & ouvindo >= 0
    ParaDeOuvir()
    return
  ParaDeOuvir()
  ?n = 1 | n = 2
    ?string.Size(codigo) = 0
      aviso = "Grave uma música primeiro."
      return
  ?n = 1
    musica.Play()
    ouvindo = time
  :?n = 2
    ?sys.Copy(codigo)
      aviso = "Copiado! Cole no script do seu jogo."
    :
      aviso = "Aqui não dá para copiar."
  :?n = 3
    notas = []
    codigo = ""
    aviso = "Limpo."
  :?n = 4 & oitava > 0
    RefazSons()
    oitava--
  :?n = 5 & oitava < 6
    RefazSons()
    oitava++
  :?n = 6
    RefazSons()
    timbre = (timbre + 1) % TIMBRES.Count()
  :?n = 7
    ritmo = (ritmo + 1) % RITMOS.Count()
  ?n > 5 & notas.Count() > 0
    Monta()

func Desenha()
  var cor = ""
  var nota = ""
  for i = 0 .. BOTOES.Count() - 1
    cor = "#7fa8c8"
    ?i = 0 & gravando
      cor = "#ff5f5f"
    ?i = 1 & ouvindo >= 0
      cor = "#a8e08a"
    draw.Box(i * 8, 0, 8, 4, cor, 1)
    >`@i * 8 + 1 + (6 - string.Size(BOTOES[i])) / 2@,1,@cor@,@BOTOES[i]@
    >`@i * 8 + 1 + (6 - string.Size(DICAS[i])) / 2@,2,#667080,@DICAS[i]@
  >`2,4,#c8c8d0,@Nome(Midi(0))@ a @Nome(Midi(TECLAS - 1))@   timbre @TIMBRES[timbre]@   ritmo @RITMOS[ritmo] / 100.0@ s
  ?gravando & inicio >= 0
    >`46,4,#ff5f5f,● @time.FormatDigital((time - inicio) / 2)@
  >`2,5,#ffd75f,@aviso@
  ?string.Size(codigo) > 0
    cor = string.Split(codigo, NL)[1]
    ?string.Size(cor) > W - 4
      cor = string.Sub(cor, 0, W - 5) + "…"
    >`2,7,#8ab4d8,@cor@
  ?!audio.available
    >`2,6,#ff8787,sem saída de som

  for t = 0 .. TECLAS - 1
    ?!pretas[t]
      cor = "#d8d8e0"
      ?agora[t] | acesas[t]
        cor = "#ffd75f"
      draw.Bg(colunas[t], KY, cor, 3, ALTO)
      >`@colunas[t] + 1@,@KY + ALTO - 3@,#303040,@string.ToUpper(LETRAS[t])@
      nota = NOMES[t % 12]
      >`@colunas[t] + 1@,@KY + ALTO - 2@,#808090,@nota@
  for t = 0 .. TECLAS - 1
    ?pretas[t]
      cor = "#202030"
      ?agora[t] | acesas[t]
        cor = "#c89020"
      draw.Bg(colunas[t], KY, cor, 3, PRETA)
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

// Os botões, com o dedo, o mouse ou o teclado.
var atalhos = ["space", "enter", "p", "l", "left", "right", "up", "down"]
for i = 0 .. BOTOES.Count() - 1
  ?touch.PressedIn(i * 8, 0, 8, 4) | keyboard.Pressed(atalhos[i])
    Botao(i)

// Pressed também: um toque rápido pode descer e subir no mesmo frame.
for t = 0 .. TECLAS - 1
  agora[t] = keyboard.Down(LETRAS[t]) | keyboard.Pressed(LETRAS[t])
  acesas[t] = false
var tecla = -1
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
