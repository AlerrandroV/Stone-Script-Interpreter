// Game used by the bundle tests: imports from a subfolder, from a script in
// that subfolder, from Stonescript/ and with new.
var util = import lib/Util
var contador = new Contador
contador.Somar()
>`0,0,#ffffff,ok @util.Dobro(21)@ @util.Nome()@ @contador.n@
