// Game used by the bundle tests: imports from a subfolder, from a script in
// that subfolder, from Stonescript/ and with new. On Android the workflow
// checks that the game ran by reading what it saves.
var util = import lib/Util
var contador = new Contador
contador.Somar()
>`0,0,#ffffff,ok @util.Dobro(21)@ @util.Nome()@ @contador.n@
storage.Set("rodou", 1)
