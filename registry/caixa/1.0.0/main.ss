// caixa 1.0.0 - molduras de texto, como janelas e placares.
//
//   var caixa = import caixa
//   >`2,1,@caixa.Topo(20)@
//   >`2,2,@caixa.Meio("Pontos: 10", 20)@
//   >`2,3,@caixa.Base(20)@

var texto = import texto

// +------+ com `largura` caracteres no total.
func Topo(largura)
  return "+" + texto.Repetir("-", largura - 2) + "+"

func Base(largura)
  return Topo(largura)

// | s    |, cortando o que não cabe.
func Meio(s, largura)
  var dentro = largura - 4
  ?string.Size(s) > dentro
    s = string.Sub(s, 0, dentro)
  return "| " + texto.Preencher(s, dentro) + " |"

// | s |, centralizado.
func Titulo(s, largura)
  var dentro = largura - 4
  ?string.Size(s) > dentro
    s = string.Sub(s, 0, dentro)
  return "| " + texto.Centralizar(s, dentro) + " |"
