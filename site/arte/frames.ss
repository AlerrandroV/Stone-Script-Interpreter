// O filme de um jogo: a cada frame, o script inteiro roda de novo.
var passo
passo = time / 6
for i = 0 .. screen.w / 14 + 1
  var x
  x = i * 14 - time / 2 % 14
  var f
  f = time / 2 / 14 + i
  draw.Box(x, 1, 13, 5, #4a4a66, 1)
  >`@x + 1@,0,#606078,▪ ▪ ▪ ▪ ▪ ▪
  >`@x + 1@,6,#606078,▪ ▪ ▪ ▪ ▪ ▪
  >`@x + 4@,1,#7fd7ff,@f@
  // A bola pula de um quadro para o outro.
  var alto
  alto = math.RoundToInt(math.Abs(math.Sin(f * 0.8)) * 2)
  >`@x + 2 + f % 9@,@4 - alto@,#ffd75f,●
