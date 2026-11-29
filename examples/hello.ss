// Primeiro script: texto, cores e teclado.
// Rode com: mindstone examples/hello.ss   (Esc sai)
config.title = "Olá, mindstone"
config.width = 50
config.height = 12

var x = 25
?key = leftBegin
  x--
?key = rightBegin
  x++
x = math.Clamp(x, 0, config.width - 1)

>`2,1,#cyan,Olá! Este é um script StoneScript no terminal.
>`2,3,Frame @time@   tecla: [@key@]
>`2,5,#rainFF,Use as setas para mover o asterisco.
>`@x@,8,#yellow,*
>`2,10,#888888,Esc para sair
