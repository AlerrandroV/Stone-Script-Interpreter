// O storage: o recorde sobrevive quando o jogo fecha.
var t
t = time % 160
draw.Box(34, 1, 16, 5, #e6c07b, 7)
draw.Bg(36, 2, #1a1a26, 12, 3)
>`37,3,#ffd75f,recorde
?t < 60
  >`4,2,#c8c8d0,jogo
  >`4,3,#a8e08a,@"[ 120 ]"@
  ?t > 20
    >`@12 + (t - 20) / 2@,3,#a8e08a,120 ►
:?t < 100
  >`4,3,#555566,(jogo fechado)
  >`45,3,#ffffff,120
:
  >`4,2,#c8c8d0,jogo
  >`45,3,#ffffff,120
  >`@math.Max(12, 32 - (t - 100) / 2)@,3,#7fd7ff,◄ 120
