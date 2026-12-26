// Do código ao app: escrever, guardar a versão, gerar.
var etapas = ["escrever", "guardar", "gerar"]
var feito
feito = time / 40 % 4
for i = 0..2
  var c
  c = #444458
  ?i < feito
    c = #a8e08a
  draw.Box(i * 12, 1, 11, 4, c, 3)
  >`@i * 12 + 1@,2,@c@,@etapas[i]@
  ?i < feito
    >`@i * 12 + 5@,3,@c@,ok
var barra
barra = time % 160 / 5
for x = 0..34
  ?x <= barra
    >`@x@,6,#7fd7ff,=
  :
    >`@x@,6,#333344,-
