// Um celular com a cobrinha rodando.
draw.Box(8, 0, 34, 7, #5a5a78, 3)
>`10,3,#5a5a78,◄
>`39,3,#5a5a78,●
draw.Box(12, 1, 26, 5, #2e2e48, 1)
for i = 0..7
  var p
  p = (time / 3 + 48 - i) % 48
  var x
  var y
  // O caminho dá a volta na tela: 21 para a direita, 3 para baixo...
  ?p < 21
    x = p
    y = 0
  :?p < 24
    x = 21
    y = p - 21
  :?p < 45
    x = 45 - p
    y = 2
  :
    x = 0
    y = 47 - p
  ?i = 0
    >`@14 + x@,@2 + y@,#00ff88,O
  :
    >`@14 + x@,@2 + y@,#00aa55,o
