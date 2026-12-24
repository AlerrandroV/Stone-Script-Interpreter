// Uma condição: a bola segue o caminho do ? ou o do :
var t
t = time % 120
var sim
sim = time / 120 % 2 = 0
var meio
meio = 22
>`2,3,#5a5a78,────────────────────
>`@meio + 8@,3,#ffffff,┤
>`@meio@,2,#ffd75f,╱‾‾‾‾‾╲
>`@meio@,3,#ffd75f,  vida?  
>`@meio@,4,#ffd75f,╲_____╱
>`@meio + 9@,1,#5a5a78,╭────────── ?  joga
>`@meio + 9@,2,#5a5a78,│
>`@meio + 9@,4,#5a5a78,│
>`@meio + 9@,5,#5a5a78,╰────────── :  fim de jogo
var x
x = 2 + t
?x < meio
  >`@x@,3,#a8e08a,●
:?t > 40 & t < 90
  ?sim
    >`@math.Min(meio + 20, meio + 10 + (t - 40) / 3)@,1,#a8e08a,●
  :
    >`@math.Min(meio + 20, meio + 10 + (t - 40) / 3)@,5,#ff875f,●
