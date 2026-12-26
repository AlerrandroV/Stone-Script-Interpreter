// Cobrinha: setas, WASD ou toque para virar, Enter para recomeçar, Esc para sair.
// O recorde fica salvo com storage.
config.title = "Cobrinha"
config.width = 40
config.height = 20
config.fps = 30

var W = 40
var H = 20
var body = []
var dx = 1
var dy = 0
var ndx = 1
var ndy = 0
var food = [0, 0]
var score = 0
var best = storage.Get("best", 0)
var alive = true
var speed = 4  // frames por passo; diminui conforme a pontuação
var head
var nx
var ny
var seg

func Hits(x, y)
  for p : body
    ?p[0] = x & p[1] = y
      return true
  return false

func PlaceFood()
  for attempt = 1..100
    food = [1 + rng % (W - 2), 2 + rng % (H - 3)]
    ?!Hits(food[0], food[1])
      return

func Reset()
  body.Clear()
  body.Add([12, 10])
  body.Add([11, 10])
  body.Add([10, 10])
  dx = 1
  dy = 0
  ndx = 1
  ndy = 0
  score = 0
  speed = 4
  alive = true
  PlaceFood()

?loc.begin
  Reset()

// Entrada: não deixa voltar por cima do próprio corpo.
?key = leftBegin & dx = 0
  ndx = -1
  ndy = 0
?key = rightBegin & dx = 0
  ndx = 1
  ndy = 0
?key = upBegin & dy = 0
  ndx = 0
  ndy = -1
?key = downBegin & dy = 0
  ndx = 0
  ndy = 1

// Toque ou clique: vira para o lado onde o dedo está, visto da cabeça.
?touch.Pressed() & alive
  nx = touch.x - body[0][0]
  ny = touch.y - body[0][1]
  ?dx = 0 & nx ! 0
    ndx = math.Sign(nx)
    ndy = 0
  ?dy = 0 & ny ! 0
    ndx = 0
    ndy = math.Sign(ny)

?alive & time % speed = 0
  dx = ndx
  dy = ndy
  head = body[0]
  nx = head[0] + dx
  ny = head[1] + dy
  ?nx < 1 | nx > W - 2 | ny < 2 | ny > H - 2 | Hits(nx, ny)
    alive = false
    ?score > best
      best = score
      storage.Set("best", best)
  :
    body.Insert(0, [nx, ny])
    ?nx = food[0] & ny = food[1]
      score++
      PlaceFood()
      ?speed > 1 & score % 5 = 0
        speed--
    :
      body.RemoveAt(body.Count() - 1)

?!alive & (key = primaryBegin | touch.Pressed())
  Reset()

// Desenho
draw.Box(0, 1, W, H - 1, #444444, 1)
>`1,0,#yellow,Pontos: @score@
>`@W - 13@,0,#888888,Recorde: @best@
>`@food[0]@,@food[1]@,#ff3333,*
for i = 0 .. body.Count() - 1
  seg = body[i]
  ?i = 0
    >`@seg[0]@,@seg[1]@,#00ff66,O
  :
    >`@seg[0]@,@seg[1]@,#00aa44,o
?!alive
  >c-5,-1,#ff4444,FIM DE JOGO
  >c-13,1,#ffffff,Enter ou toque para recomeçar
