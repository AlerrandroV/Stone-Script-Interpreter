// As barras de uma melodia que passa.
var notas = [3, 5, 6, 5, 3, 1, 2, 3, 4, 6, 7, 6, 4, 2, 1, 2]
var n = math.Min(screen.w / 3, 28)
var agora
agora = time / 6
for i = 0..n - 1
  var h
  h = notas[(i + agora) % 16]
  var c
  c = #3a5a78
  ?i = n / 2
    c = #ffd75f
  draw.Box(i * 3, 7 - h, 2, h, c, 1)
  draw.Bg(i * 3, 7 - h, c, 2, h)
