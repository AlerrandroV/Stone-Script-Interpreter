// As teclas acendem sozinhas; clique aqui e aperte as suas.
var teclas = [[q, 0, 0], [w, 1, 0], [e, 2, 0], [a, 0, 1], [s, 1, 1], [d, 2, 1], [up, 6, 0], [left, 5, 1], [down, 6, 1], [right, 7, 1]]
var rotulos = [Q, W, E, A, S, D, "↑", "←", "↓", "→"]
for i = 0..9
  var k
  k = teclas[i]
  var x
  x = 2 + k[1] * 6 + k[2]
  var y
  y = k[2] * 3
  var acesa = false
  acesa = keyboard.Down(k[0]) | time / 9 % 23 = i * 2
  ?acesa
    draw.Bg(x, y, #ffd75f, 5, 3)
    draw.Box(x, y, 5, 3, #000000, 3)
    >`@x + 2@,@y + 1@,#000000,@rotulos[i]@
  :
    draw.Box(x, y, 5, 3, #5a5a78, 3)
    >`@x + 2@,@y + 1@,#c8c8d0,@rotulos[i]@
