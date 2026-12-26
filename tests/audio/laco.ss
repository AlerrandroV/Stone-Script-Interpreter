// Plays without end: the test of the sound on the web.
var s = audio.Tone("saw", 220, 0.3)
s.loop = true
?loc.begin
  s.Play()
>`0,0,@audio.available@ @s.playing@
