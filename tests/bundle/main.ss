// Game used by the bundle tests: imports from a subfolder, from a script in
// that subfolder, from Stonescript/, with new and a Lua module. On Android the workflow
// checks that the game ran by reading what it saves.
var util = import lib/Util
var contador = new Contador
var calc = lua.Import("calc")
contador.Somar()
>`0,0,#ffffff,ok @util.Dobro(21)@ @util.Nome()@ @contador.n@ lua @calc.Soma(2, 3)@
storage.Set("rodou", calc.Soma(0, 1))
