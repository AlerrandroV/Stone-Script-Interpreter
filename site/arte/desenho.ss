// Um quadro pintado célula a célula, com draw.Bg e uma letra por cima.
for y = 0 .. screen.h - 1
  for x = 0 .. math.Min(screen.w, 72) - 1
    var v = 0
    v = math.Sin(x * 0.16 + time * 0.05) + math.Sin(y * 0.6 - time * 0.04) + math.Sin((x + y) * 0.1)
    ?v > 1.2
      >`@x@,@y@,#ffd75f,█
    :?v > 0.5
      >`@x@,@y@,#d7875f,▓
    :?v > -0.3
      >`@x@,@y@,#875f87,▒
    :?v > -1.1
      >`@x@,@y@,#3a3a66,░
