// Lua é "lua" mesmo: uma bola em órbita da pedra.
var a
a = time * 0.05
var x
x = 26 + math.RoundToInt(math.Cos(a) * 21)
var y
y = 3 + math.RoundToInt(math.Sin(a) * 2.6)
for i = 0..39
  >`@26 + math.RoundToInt(math.Cos(i * 0.157) * 21)@,@3 + math.RoundToInt(math.Sin(i * 0.157) * 2.6)@,#2e2e48,·
?math.Sin(a) < 0
  >`@x - 1@,@y@,#d7afff,(●)
draw.Box(17, 1, 19, 5, #ffd75f, 3)
>`20,3,#ffd75f, StoneScript 
?math.Sin(a) >= 0
  >`@x - 1@,@y@,#d7afff,(●)
