// Caixas na esteira, do índice para a pasta packages/.
var nomes = [texto, caixa, json, markdown]
var cores = [#a8e08a, #ffd75f, #d7afff, #7fd7ff]
var fim
fim = math.Min(screen.w, 70)
for x = 0 .. fim - 1
  >`@x@,5,#44445a,@string.Sub("═╪══", (x + 400 - time / 4) % 4, 1)@
for i = 0..3
  var x0
  x0 = (time / 4 + i * 18) % 72 - 10
  draw.Box(x0, 2, 12, 3, cores[i], 1)
  >`@x0 + 2@,3,@cores[i]@,@nomes[i]@
>`0,0,#707080,$ mindstone pkg install @nomes[time / 72 % 4]@
