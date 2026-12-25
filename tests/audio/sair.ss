// Plays for half a second and leaves: the test of the sound output.
var s = audio.Frequencies([440, 880], 0.2)
s.loop = true
?loc.begin
  s.Play()
?time > 15
  loc.Leave()
