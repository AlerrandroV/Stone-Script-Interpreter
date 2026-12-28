// Novidades: as últimas versões do MindStone, direto do GitHub.
// Mostra o http e o json: pedir, esperar, mostrar e tratar a falta de internet.
//   mindstone examples/noticias.ss

config.width = 46
config.height = 18
config.title = "Novidades"

var LINK = "https://api.github.com/repos/AlerrandroV/Stone-Script-Interpreter/releases?per_page=5"
var pedido = null
var versoes = []
var aviso = ""
var girar = ["|", "/", "-", "\"]

func Pede()
  aviso = ""
  pedido = http.Get(LINK, ["Accept", "application/vnd.github+json"])

// Fica só com o que a tela mostra.
func Recebe()
  var lista = pedido.Json()
  ?!pedido.ok | lista = null
    aviso = pedido.error
    ?string.Size(aviso) = 0
      aviso = "o site respondeu " + pedido.status
    return
  versoes = []
  for v : lista
    versoes.Add([v.Get("tag_name", "?"), string.Sub(v.Get("published_at", "----------"), 0, 10), v.Get("assets", []).Count()])

?loc.begin
  Pede()
?pedido ! null
  ?pedido.done
    Recebe()
    pedido = null
?pedido = null & (key = primaryBegin | keyboard.Pressed("enter") | touch.Pressed())
  Pede()

draw.Box(0, 0, 46, 3, #e6c07b, 2)
>`3,1,#ffd75f,Novidades do MindStone
?versoes.Count() = 0 & pedido ! null
  >`3,5,#8a8a99,Carregando...
var linha
linha = 4
for v : versoes
  >`3,@linha@,#ffffff,@v[0]@
  >`14,@linha@,#7fd7ff,@v[1]@
  >`27,@linha@,#8a8a99,@v[2]@ arquivos
  linha = linha + 2
?string.Size(aviso) > 0
  // Um aviso comprido passa para a linha de baixo.
  var partes
  partes = string.Break(aviso, 40)
  linha = 14
  for p : partes
    ?linha < 17
      >`3,@linha@,#ff6b6b,@p@
      linha++
?pedido ! null
  >`3,17,#ffd75f,@girar[time / 4 % 4]@
:
  >`3,17,#8a8a99,Toque ou Enter para atualizar
