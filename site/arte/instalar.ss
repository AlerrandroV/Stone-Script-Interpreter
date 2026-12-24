// Um terminal que instala e roda um jogo.
var linhas = ["$ curl -fsSL .../install.sh | bash", "", "$ mindstone snake.ss"]
var t
t = time % 240
draw.Box(0, 0, screen.w, screen.h, #4a4a66, 3)
>`2,0,#7fd7ff, terminal 
var n
n = math.Min(t / 2, string.Size(linhas[0]))
>`2,1,#e8e8f0,@string.Sub(linhas[0], 0, n)@
?t > 80
  var largura = 24
  var feito
  feito = math.Min(largura, (t - 80) / 3)
  for i = 0 .. largura - 1
    ?i < feito
      >`@2 + i@,2,#a8e08a,█
    :
      >`@2 + i@,2,#333344,░
  >`@4 + largura@,2,#c8c8d0,@feito * 100 / largura@%
?t > 160
  n = math.Min((t - 160) / 2, string.Size(linhas[2]))
  >`2,4,#e8e8f0,@string.Sub(linhas[2], 0, n)@
?t > 205
  var s
  s = (t - 205) % 34
  >`@24 + s@,4,#00cc66,ooooO
?t % 20 < 10
  >`2,5,#ffd75f,_
