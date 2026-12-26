// O texto do script passa pelas etapas do interpretador.
var etapas = [linhas, lexer, parser, "executa", tela]
var t
t = time / 14 % 7
for i = 0..4
  var x
  x = 1 + i * 13
  ?x + 10 < screen.w
    ?i = t
      draw.Box(x, 2, 10, 3, #ffd75f, 2)
      >`@x + 2@,3,#ffffff,@etapas[i]@
    :
      draw.Box(x, 2, 10, 3, #4a4a66, 1)
      >`@x + 2@,3,#9090a0,@etapas[i]@
    ?i < 4 & x + 12 < screen.w
      >`@x + 10@,3,#5a5a78,──►
var passos = [">Oi", "[>] [Oi]", "[print]", "Oi → (0,0)", "Oi"]
?t < 5
  >`@2 + t * 13@,5,#a8e08a,@passos[t]@
