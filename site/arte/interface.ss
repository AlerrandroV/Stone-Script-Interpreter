// Uma janela que se monta sozinha com os componentes da ui.
var p
var b
var t
var barra
?loc.begin
  p = ui.AddPanel()
  p.style = 3
  p.color = #7fd7ff
  p.clip = true
  p.w = 4
  p.h = 7
  t = ui.AddText("Olá! Eu sou um [color=#ffd75f]painel[/color].")
  t.y = -2
  t.h = 1
  p.Add(t)
  b = ui.AddButton()
  b.text = "Botão"
  b.w = 13
  b.h = 3
  b.y = 1
  p.Add(b)
var f
f = time % 180
?f < 40
  p.w = 4 + f
:?f > 150
  p.w = math.Max(4, 44 - (f - 150) * 2)
?f / 12 % 2 = 0
  b.bcolor = #ffd75f
:
  b.bcolor = #5a5a78
