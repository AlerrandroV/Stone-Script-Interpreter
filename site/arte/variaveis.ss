// Valores entrando em caixas com nome.
var nomes = [vida, nome, vivo, itens]
var valores = ["100", "Ana", "true", "[3, 7]"]
var cores = [#d7afff, #e6c07b, #ff87af, #a8e08a]
var t
t = time % 200
for i = 0..3
  var x
  x = 2 + i * 13
  ?x + 11 < screen.w
    draw.Box(x, 3, 11, 3, #5a5a78, 3)
    >`@x + 2@,6,#7fd7ff,@nomes[i]@
    var quando
    quando = 10 + i * 30
    ?t > quando
      >`@x + 2@,@math.Min(4, (t - quando) / 5)@,@cores[i]@,@valores[i]@
