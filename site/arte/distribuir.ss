// Um script entra na máquina e sai como programa para cada sistema.
var saidas = ["jogo.exe", "Jogo.app", "jogo.apk", "jogo.html", "jogo (Linux)"]
var cores = [#7fd7ff, #e8e8f0, #a8e08a, #ffd75f, #ff875f]
var t
t = time % 75
var n
n = time / 75 % 5
draw.Box(16, 1, 19, 5, #ffd75f, 2)
>`18,3,#e8e8f0,mindstone build
>`3,3,#44445a,─────────────
>`35,3,#44445a,──────────────────
?t < 28
  >`@2 + t / 3@,3,#d7afff,jogo.ss
:?t < 48
  for i = 0..4
    >`@18 + (time + i * 3) % 15@,@2 + i % 2 * 2@,#ffd75f,*
:
  >`@36 + (t - 48) / 5@,3,@cores[n]@,@saidas[n]@
