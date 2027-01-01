// Um programa sem tela: recebe argumentos, escreve a resposta e termina.
var t
t = time % 240
func Comando(linha, texto, inicio)
  ?t >= inicio
    >`2,@linha@,#a8e08a,$
    >`4,@linha@,#ffffff,@string.Sub(texto, 0, math.Min((t - inicio) / 2, string.Size(texto)))@
draw.Box(0, 0, 46, 7, #7fd7ff, 2)
Comando(1, "mindstone --text soma.ss 20 22", 0)
?t > 70
  >`2,2,#ffd75f,42
Comando(3, "mindstone --text --files . lista.ss", 90)
?t > 170
  >`2,4,#ffd75f,a.txt  b.txt  docs/
Comando(5, "", 185)
