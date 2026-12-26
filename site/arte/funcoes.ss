// Uma máquina: entra um número, sai o resultado.
var t
t = time % 90
var n
n = time / 90 % 9 + 1
draw.Box(18, 1, 17, 5, #7fd7ff, 4)
>`21,3,#ffd75f,Dobro( n )
>`4,3,#444458,──────────────
>`35,3,#444458,──────────────►
?t < 30
  >`@4 + t / 2@,3,#d7afff,(@n@)
:?t < 55
  for i = 0..6
    >`@20 + (i * 2 + time / 2) % 14@,5,#ffd75f,·
  >`25,2,#606078,@string.Sub("|/-\", time / 3 % 4, 1)@
:
  >`@35 + (t - 55) / 3@,3,#a8e08a,(@n * 2@)
