// A game with sound files, for the test of `mindstone build`.
// audio.Load("comentario.wav") in a comment does not count.
var toca = import lib/toca
var a = audio.Load("sons/a.wav")
var b = lua.Import("lib/lua")
var nome = "a"
?loc.begin
  a.Play()
  b.play()
>`0,0,ok @a.length@ @b.length()@ @toca.n@
?false
  audio.Load("sons/" + nome + ".wav")
  audio.Load(nome)
  audio.Load("falta.wav")
  audio.Load("../fora.wav")
