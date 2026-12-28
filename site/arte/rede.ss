// Um pedido vai até o site, a resposta volta, e o jogo não para.
var t
t = time % 120
draw.Box(0, 1, 14, 5, #a8e08a, 2)
>`5,2,#a8e08a,jogo
>`6,3,#ffffff,@string.Sub("|/─\", time / 4 % 4, 1)@
draw.Box(44, 1, 14, 5, #7fd7ff, 2)
>`48,2,#7fd7ff,https
>`46,3,#8a8a99,um site
?t < 50
  >`@15 + t / 2@,2,#ffd75f,Get ►
  >`16,4,#555566,r.done = false
:?t < 90
  >`@math.Max(15, 36 - (t - 50) / 2)@,4,#d7afff,◄ 200
  >`16,2,#555566,r.done = false
:
  >`16,3,#a8e08a,r.done = true
