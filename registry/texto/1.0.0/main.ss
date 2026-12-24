// texto 1.0.0 - repetir, preencher e centralizar texto.
//
//   var texto = import texto
//   >`0,0,@texto.Centralizar("Fim de jogo", 40)@

// s repetido n vezes.
func Repetir(s, n)
  var r = ""
  ?n > 0
    for i = 1 .. n
      r = r + s
  return r

// s com espaços à direita até ter `largura` caracteres.
func Preencher(s, largura)
  return s + Repetir(" ", largura - string.Size(s))

// s com espaços à esquerda até ter `largura` caracteres.
func PreencherEsq(s, largura)
  return Repetir(" ", largura - string.Size(s)) + s

// s no meio de `largura` caracteres; a sobra ímpar fica à direita.
func Centralizar(s, largura)
  var falta = largura - string.Size(s)
  ?falta <= 0
    return s
  var esq = math.FloorToInt(falta / 2)
  return Repetir(" ", esq) + s + Repetir(" ", falta - esq)
