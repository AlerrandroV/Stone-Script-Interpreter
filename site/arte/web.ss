// Um globo de pontos girando: longitude vira coluna, com a face da frente.
var mapa = ["      .oooo.    ..ooooooooo.   ", "    .oooooo   .ooooooooooooo.  ", "     'ooo.    .ooooo'ooooo'    ", "       'oo.   'oooo.  'o' .o.  ", "       .ooo.   .ooo'    .oooo  ", "        'oo     'o       'oo'  ", "         o'                    "]
var meias = [7, 11, 13, 14, 13, 11, 7]
for l = 0..6
  var r
  r = meias[l]
  for c = 0 - r .. r
    var lon = 0
    lon = math.FloorToInt((math.Asin(c / (r + 0.5)) / math.pi + 0.5) * 15 + time / 5) % 31
    ?string.Equals(string.Sub(mapa[l], lon, 1), " ")
      >`@18 + c@,@l@,#24406a,·
    :
      >`@18 + c@,@l@,#a8e08a,@string.Sub(mapa[l], lon, 1)@
>`38,1,#7fd7ff,https://
>`38,2,#c8c8d0,um arquivo .html
>`38,3,#c8c8d0,sem servidor
>`38,5,#707080,@string.Sub("▁▂▃▄▅▆▇█▇▆▅▄▃▂▁▂▃▄▅▆▇█▇▆▅▄▃▂", time / 3 % 14, 12)@
