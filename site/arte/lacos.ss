// for i = 1..8: cada volta acende uma casa e soma.
var i
i = time / 12 % 10
var soma = 0
soma = 0
for n = 1..8
  var x
  x = 2 + (n - 1) * 6
  ?n <= i
    soma = soma + n
    draw.Box(x, 2, 5, 3, #a8e08a, 1)
    >`@x + 2@,3,#ffffff,@n@
  :
    draw.Box(x, 2, 5, 3, #333344, 1)
    >`@x + 2@,3,#555566,@n@
?i >= 1 & i <= 8
  >`@4 + (i - 1) * 6@,1,#ffd75f,▼
>`2,0,#7fd7ff,for i = 1..8
>`2,6,#c8c8d0,i = @math.Clamp(i, 1, 8)@   soma = @soma@
