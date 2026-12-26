// Três bolas no mesmo tempo, cada uma com uma curva.
var larg = math.Min(screen.w - 12, 60)
var t
t = (time % 90) / 70.0
var nomes = [linear, inOutSine, outBounce]
var cores = [#7fd7ff, #a8e08a, #ffd75f]
for i = 0..2
  var x
  x = 11 + math.RoundToInt(math.Ease(nomes[i], t) * (larg - 1))
  >`0,@1 + i * 2@,#808090,@nomes[i]@
  for j = 0..larg / 3
    >`@11 + j * 3@,@1 + i * 2@,#333344,.
  >`@x@,@1 + i * 2@,@cores[i]@,●
