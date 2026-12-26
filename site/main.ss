// O site do manual do MindStone. A interface inteira é este script: o menu,
// a busca, a página e os exemplos são componentes da ui, e o texto vem dos
// arquivos docs/manual/*.md, em quatro idiomas. Como rodar e publicar: site/README.md
config.background = #0b0b12
config.border = false
config.fit = true
config.fps = 30

var md = import markdown
var txt = import textos

var REPO = "https://github.com/AlerrandroV/Stone-Script-Interpreter"
var AMARELO = #ffd75f
var AZUL = #7fd7ff
var CLARO = #e8e8f0
var APAGADO = #707080
var BORDA = #2e2e40
var FUNDO = #0b0b12
var FUNDO_MENU = #101019
var DESTAQUE = #24243a

var MENU_W = 30        // largura do menu lateral
var LARGURA_MAX = 92   // o texto não passa disso: linhas longas cansam

// O sumário: [[seção, [[título, página], ...]], ...] e a lista corrida.
var secoes = []
var paginas = []

var pagina = ""        // "" é a capa
var idioma = -1        // a posição em txt.IDIOMAS
var caminho = null     // o último web.path que este script tratou
var rolagem            // a área da página
var menu = null        // o menu, quando aparece
var menu_aberto = false
var botoes_menu = []   // [[botão, página], ...]
var botoes_pagina = [] // [[botão, ação, valor], ...]
var artes = []         // palcos que param quando a animação é desligada
var animado = storage.Get("animado", true)
var largura_tela = 0
var altura_tela = 0
var ancora_pedida = ""
var chegada = 0        // frame em que a página abriu, para a transição
var recado = ""
var idiomas = null     // a lista de idiomas, quando aberta
var posicao = 0
var secao = ["", 0]
var jogos = []         // palcos que só andam com o teclado, ou depois de um toque
var recado_ate = 0

// Busca
var busca = null
var campo
var lista
var contagem
var indice = []        // [página, título, âncora, texto simples, texto]
var a_indexar = 0
var achados = []

// ---------------------------------------------------------------- sumário

// A pasta do idioma no manual e no endereço: "" em português, ou "en/".
func Pasta()
  ?idioma <= 0
    return ""
  return txt.IDIOMAS[idioma][0] + "/"

// O idioma de quem abre um endereço sem idioma: o que a pessoa escolheu antes
// ou o do navegador. Sem tradução para ele, inglês.
func IdiomaPreferido()
  var codigo = storage.Get("idioma", "")
  ?string.Size(codigo) = 0
    codigo = web.language
  ?string.Size(codigo) = 0
    return 0
  var i = txt.DoCodigo(codigo)
  ?i < 0
    return 1
  return i

func UsarIdioma(i)
  idioma = i
  txt.idioma = i
  md.avisos = txt.AVISOS[i]
  rolagem = null
  indice = []
  a_indexar = 0
  achados = []
  LerSumario()

func LerSumario()
  var atual = null
  secoes = []
  paginas = []
  for b : md.Ler(file.Read("manual/" + Pasta() + "README.md"))
    ?b[0] = "titulo" & b[1] = 2
      atual = [md.SemMarcas(b[2]), []]
      secoes.Add(atual)
    :?b[0] = "lista" & atual ! null
      for item : b[1]
        var s = item[2]
        var meio = string.IndexOf(s, "](")
        var fim = string.IndexOf(s, ".md)")
        ?meio > 0 & fim > meio
          var nome = string.Sub(s, meio + 2, fim - meio - 2)
          atual[1].Add([string.Sub(s, 1, meio - 1), nome])
          paginas.Add([string.Sub(s, 1, meio - 1), nome, atual[0]])

func IndiceDaPagina(nome)
  ?paginas.Count() = 0
    return -1
  for i = 0 .. paginas.Count() - 1
    ?string.Equals(paginas[i][1], nome)
      return i
  return -1

// -------------------------------------------------------------- navegação

func Avisar(texto)
  recado = texto
  recado_ate = time + 90

// Vai para uma página (e uma seção dela) e muda o endereço do navegador.
func Ir(nome, ancora)
  var novo = "/" + Pasta() + nome
  ?string.Size(ancora) > 0
    novo = novo + "/" + ancora
  menu_aberto = false
  web.path = novo
  Abrir(novo)

// Mostra a página de um endereço como "/lacos/contar" ou "/en/lacos/counting".
func Abrir(endereco)
  caminho = endereco
  var partes = string.Split(endereco, "/", true)
  var lingua = -1
  ?partes.Count() > 0
    ?string.Size(partes[0]) = 2
      lingua = txt.DoCodigo(partes[0])
  ?lingua >= 0
    partes.RemoveAt(0)
  :
    lingua = IdiomaPreferido()
  ?lingua ! idioma
    UsarIdioma(lingua)
  var nome = ""
  ancora_pedida = ""
  ?partes.Count() > 0
    nome = partes[0]
  ?partes.Count() > 1
    ancora_pedida = partes[1]
  var mesma = string.Equals(nome, pagina) & rolagem ! null
  pagina = nome
  FecharBusca()
  ?mesma & string.Size(ancora_pedida) > 0
    RolarAte(ancora_pedida)
    return
  chegada = time
  Montar()

func RolarAte(ancora)
  var y = md.Posicao(ancora)
  ?y < 0
    Avisar(txt.T("secao_sumiu"))
    return
  // A folha começa na linha 1, e o corpo dela na 2.
  rolagem.scrollY = y + 2

func Vizinha(passo)
  var i = IndiceDaPagina(pagina) + passo
  ?string.Size(pagina) = 0 & passo < 0
    return
  ?i >= 0 & i < paginas.Count()
    Ir(paginas[i][1], "")
  :?i = -1 & passo < 0
    Ir("", "")

// Um link do texto foi clicado.
func Clicou(texto, destino)
  ?md.Comeca(destino, "http")
    Externo(destino)
  :?md.Comeca(destino, "#")
    Ir(pagina, string.Sub(destino, 1))
  :
    var corte = string.IndexOf(destino, ".md")
    var nome = string.Sub(destino, 0, corte)
    var ancora = md.Resto(destino, corte + 4)
    ?nome = README
      nome = ""
    Ir(nome, ancora)

func Externo(url)
  ?!web.Open(url)
    Avisar(txt.T("abra") + url)

// ------------------------------------------------------------ componentes

func Botao(pai, texto, x, y, cor)
  var b = ui.AddButton()
  b.style = 0
  b.h = 1
  b.text = texto
  b.w = string.Size(texto)
  b.tcolor = cor
  b.hcolor = AMARELO
  b.anchor = top_left
  b.dock = top_left
  b.x = x
  b.y = y
  pai.Add(b)
  return b

func Acao(pai, texto, x, y, cor, acao, valor)
  var b = Botao(pai, texto, x, y, cor)
  b.bg = DESTAQUE
  b.SetPressed(ApertouAcao)
  botoes_pagina.Add([b, acao, valor])
  return b

func ApertouAcao(b)
  for item : botoes_pagina
    ?item[0] = b
      var valor = item[2]
      ?item[1] = "ir"
        Ir(valor, "")
      :?item[1] = "externo"
        Externo(valor)
      :?item[1] = "copiar"
        ?web.Copy(valor)
          Avisar(txt.T("copiado"))
        :
          Avisar(txt.T("copiar_so_web"))
      :?item[1] = "idioma"
        EscolherIdioma(valor)
      :?item[1] = "reiniciar"
        valor.Restart()
        valor.paused = false
        valor.focused = jogos.Contains(valor)
      :?item[1] = "pausar"
        ?jogos.Contains(valor)
          valor.focused = !valor.focused
        :
          valor.paused = !valor.paused
      return

func AlternarMenu()
  menu_aberto = !menu_aberto
  MontarMenu()

func ApertouMenu(b)
  for item : botoes_menu
    ?item[0] = b
      Ir(item[1], "")
      return

func AlternarAnimacao()
  animado = !animado
  storage.Set("animado", animado)
  for a : artes
    a.paused = !animado
  ?animado
    Avisar(txt.T("animacoes_sim"))
  :
    Avisar(txt.T("animacoes_nao"))

func AlternarTamanho()
  ?config.zoom < 3
    config.zoom = config.zoom + 1
  :
    config.zoom = 1
  storage.Set("zoom", config.zoom)

// A lista de idiomas, embaixo do botão do topo.
func AlternarIdiomas()
  ?idiomas ! null
    FecharIdiomas()
    return
  idiomas = ui.AddPanel()
  idiomas.style = 3
  idiomas.color = AMARELO
  idiomas.bg = FUNDO_MENU
  idiomas.w = 15
  idiomas.h = txt.IDIOMAS.Count() + 2
  idiomas.anchor = top_right
  idiomas.dock = top_right
  idiomas.x = -1
  idiomas.y = 2
  var y = 1
  for l : txt.IDIOMAS
    var cor = CLARO
    ?y - 1 = idioma
      cor = AMARELO
    var b = Acao(idiomas, " " + l[1], 1, y, cor, "idioma", y - 1)
    b.w = 13
    b.align = left
    b.bg = FUNDO_MENU
    y++

func FecharIdiomas()
  ?idiomas ! null
    idiomas.Recycle()
    idiomas = null

// A mesma página em outro idioma.
func EscolherIdioma(i)
  storage.Set("idioma", txt.IDIOMAS[i][0])
  FecharIdiomas()
  ?i ! idioma
    UsarIdioma(i)
    Ir(pagina, "")

func Inicio()
  Ir("", "")

func AbrirRepositorio()
  Externo(REPO)

// ------------------------------------------------------------------- menu

func TemMenuFixo()
  return screen.w >= 100

func MontarMenu()
  ?menu ! null
    menu.Recycle()
    menu = null
  botoes_menu = []
  ?!TemMenuFixo() & !menu_aberto
    return
  menu = ui.AddScroll()
  menu.anchor = top_left
  menu.dock = top_left
  menu.y = 2
  menu.w = MENU_W
  ?!TemMenuFixo()
    menu.w = screen.w
  menu.h = screen.h - 2
  menu.bg = FUNDO_MENU
  menu.color = BORDA
  var y = 1
  y = ItemDoMenu(txt.T("inicio"), "", y)
  for s : secoes
    y++
    var t = ui.AddText(md.Cru(s[0]))
    t.color = AZUL
    t.h = 1
    t.anchor = top_left
    t.dock = top_left
    t.x = 2
    t.y = y
    menu.Add(t)
    y++
    for p : s[1]
      y = ItemDoMenu(p[0], p[1], y)
  // A página atual sempre à vista.
  for item : botoes_menu
    ?string.Equals(item[1], pagina) & item[0].y > menu.h - 4
      menu.scrollY = item[0].y - menu.h / 2

func ItemDoMenu(texto, nome, y)
  var atual = string.Equals(nome, pagina)
  var marca = "  "
  ?atual
    marca = "▸ "
  var b = Botao(menu, " " + marca + texto, 1, y, #b0b0bc)
  b.w = menu.w - 3
  b.align = left
  ?atual
    b.bg = DESTAQUE
    b.tcolor = AMARELO
  b.SetPressed(ApertouMenu)
  botoes_menu.Add([b, nome])
  return y + 1

// -------------------------------------------------------------- cabeçalho

func MontarTopo()
  var p = ui.AddPanel()
  p.style = 0
  p.bg = FUNDO_MENU
  p.w = screen.w
  p.h = 2
  p.anchor = top_left
  p.dock = top_left
  var x = 1
  ?!TemMenuFixo()
    var texto = " ≡ " + txt.T("menu") + " "
    Botao(p, texto, 0, 0, CLARO).SetPressed(AlternarMenu)
    x = 1 + string.Size(texto)
  Botao(p, "◆ MINDSTONE", x, 0, AMARELO).SetPressed(Inicio)
  var direita = screen.w
  var nome = " " + string.ToUpper(txt.IDIOMAS[idioma][0]) + " "
  var tamanho = " A± "
  var movimento = " ≈ "
  ?TemMenuFixo()
    nome = " " + txt.IDIOMAS[idioma][1] + " ▼ "
    tamanho = " " + txt.T("tamanho") + " "
    movimento = " " + txt.T("animacoes") + " "
  direita = NoTopo(p, nome, direita, AlternarIdiomas)
  ?screen.w >= 80
    direita = NoTopo(p, " GitHub ", direita, AbrirRepositorio)
  direita = NoTopo(p, tamanho, direita, AlternarTamanho)
  direita = NoTopo(p, movimento, direita, AlternarAnimacao)
  NoTopo(p, " / " + txt.T("buscar") + " ", direita, AbrirBusca)
  md.Fio(p, 0, 1, screen.w, "─", BORDA)

// Um botão que termina na coluna `direita`; devolve onde ele começa.
func NoTopo(p, texto, direita, f)
  var x = direita - string.Size(texto)
  Botao(p, texto, x, 0, CLARO).SetPressed(f)
  return x

// ----------------------------------------------------------------- página

func LarguraDoTexto()
  var livre = screen.w - 4
  ?TemMenuFixo()
    livre = screen.w - MENU_W - 6
  return math.Min(LARGURA_MAX, livre)

func NoIdioma(arquivo)
  return txt.Codigo(file.Read(arquivo), md.ASPAS)

// Um palco com um script da pasta arte/ ou um exemplo.
func Palco(pai, codigo, x, y, w, h)
  var s = ui.AddStage(codigo)
  s.anchor = top_left
  s.dock = top_left
  s.x = x
  s.y = y
  s.w = w
  s.h = h
  pai.Add(s)
  return s

// <!-- arte: nome altura -->   uma ilustração animada de site/arte
// <!-- jogo: nome larguraxaltura -->   um jogo de examples/, para jogar aqui
func Comentario(painel, texto, y, largura)
  var partes = string.Split(texto, " ", true)
  ?partes.Count() < 2
    return 0
  var nome = partes[1]
  ?partes[0] = "arte:"
    var h = 7
    ?partes.Count() > 2
      h = int.Parse(partes[2])
    var a = Palco(painel, NoIdioma("arte/" + nome + ".ss"), 0, y, largura, h)
    a.paused = !animado
    artes.Add(a)
    return h
  ?partes[0] = "jogo:"
    var medida = string.Split(partes[2], "x")
    var w = int.Parse(medida[0])
    ?w > largura
      return md.Texto(painel, string.Format(txt.T("estreito"), w), 0, y, largura, APAGADO)
    return Moldura(painel, NoIdioma(nome + ".ss"), y, w, int.Parse(medida[1]), txt.T("clique_para_jogar"), false, true)
  return 0

// Palco com moldura e botões. Devolve a altura.
func Moldura(painel, codigo, y, w, h, legenda, parado, jogo)
  var caixa = ui.AddPanel()
  caixa.style = -3
  caixa.color = #4a4a66
  caixa.w = w + 2
  caixa.h = h + 2
  md.Por(painel, caixa, 0, y)
  var s = Palco(caixa, codigo, 1, 1, w, h)
  s.paused = parado
  ?jogo
    jogos.Add(s)
  var x = 0
  x = x + Acao(painel, " ▶‖ ", x, y + h + 2, CLARO, "pausar", s).w + 1
  x = x + Acao(painel, " " + txt.T("reiniciar") + " ", x, y + h + 2, CLARO, "reiniciar", s).w + 1
  x = x + Acao(painel, " " + txt.T("copiar") + " ", x, y + h + 2, CLARO, "copiar", codigo).w + 1
  ?painel.w - x >= string.Size(legenda) & string.Size(legenda) > 0
    md.Texto(painel, legenda, x, y + h + 2, string.Size(legenda), APAGADO)
  return h + 3

// Exemplos: ```stonescript rodar 40x8 mostra o resultado logo abaixo.
func DepoisDoCodigo(painel, bloco, y, largura)
  var opcoes = string.Split(bloco[3], " ", true)
  ?opcoes.Count() = 0
    return 0
  ?!string.Equals(opcoes[0], "rodar")
    return 0
  var w = 40
  var h = 6
  ?opcoes.Count() > 1
    var medida = string.Split(opcoes[1], "x")
    w = int.Parse(medida[0])
    h = int.Parse(medida[1])
  return Moldura(painel, bloco[2], y, math.Min(w, largura - 2), h, "", !animado, false)

func Texto(pai, marcado, x, y, largura, cor)
  return md.Texto(pai, marcado, x, y, largura, cor)

func MontarCapa(pai, largura)
  var capa = Palco(pai, file.Read("arte/capa.ss"), 0, 0, largura, 17)
  capa.paused = !animado
  artes.Add(capa)
  var y = 18
  y = y + Texto(pai, txt.T("lema"), 0, y, largura, CLARO) + 1
  y = y + Texto(pai, string.Format(txt.T("apresentacao"), "[color=#ffd75f]mindstone[/color]"), 0, y, largura, #c8c8d0) + 1
  var x = Acao(pai, "  " + txt.T("comecar") + "  ", 0, y, AMARELO, "ir", "instalacao").w + 2
  x = x + Acao(pai, "  " + txt.T("primeiro_jogo") + "  ", x, y, CLARO, "ir", "primeiro-jogo").w + 2
  ?x + string.Size(txt.T("jogar")) + 4 > largura
    x = 0
    y = y + 2
  Acao(pai, "  " + txt.T("jogar") + "  ", x, y, CLARO, "ir", "exemplos")
  y = y + 3
  for s : secoes
    y = y + Texto(pai, "── " + md.Cru(s[0]) + " ──", 0, y, largura, AZUL)
    var linha = ""
    for p : s[1]
      ?string.Size(linha) > 0
        linha = linha + "  [color=#44445a]·[/color]  "
      linha = linha + "[link=" + p[1] + ".md][color=#5fafff]" + p[0] + "[/color][/link]"
    y = y + Texto(pai, linha, 0, y, largura, APAGADO) + 1
  return y

func Montar()
  ui.Clear()
  menu = null
  idiomas = null
  botoes_pagina = []
  jogos = []
  artes = []
  busca = null
  var largura = LarguraDoTexto()
  rolagem = ui.AddScroll()
  rolagem.anchor = top_left
  rolagem.dock = top_left
  rolagem.color = #4a4a66
  rolagem.y = 2
  rolagem.h = screen.h - 2
  rolagem.w = screen.w
  ?TemMenuFixo()
    rolagem.x = MENU_W
    rolagem.w = screen.w - MENU_W
  var folha = ui.AddPanel()
  folha.style = 0
  folha.anchor = top_left
  folha.dock = top_left
  folha.x = math.Max(2, (rolagem.w - 1 - largura) / 2)
  folha.y = 1
  folha.w = largura
  rolagem.Add(folha)

  var y = 0
  var i = IndiceDaPagina(pagina)
  config.title = "MindStone: " + txt.T("titulo")
  ?string.Size(pagina) = 0
    y = MontarCapa(folha, largura)
  :?i < 0
    y = md.Montar(folha, md.Ler("# " + txt.T("sem_pagina")), largura)
    y = y + Texto(folha, txt.T("sem_pagina_2"), 0, y, largura, CLARO) + 1
  :
    config.title = paginas[i][0] + " · MindStone"
    Texto(folha, md.Cru(paginas[i][2]) + "  ›  " + md.Cru(paginas[i][0]), 0, 0, largura, APAGADO)
    var corpo = ui.AddPanel()
    corpo.style = 0
    corpo.w = largura
    md.Por(folha, corpo, 0, 2)
    y = md.Montar(corpo, md.Ler(file.Read("manual/" + Pasta() + pagina + ".md")), largura)
    corpo.h = y
    y = y + 3
    md.Fio(folha, 0, y - 1, largura, "─", BORDA)
    var x = 0
    ?i > 0
      x = Acao(folha, " ◄ " + paginas[i - 1][0] + " ", 0, y, CLARO, "ir", paginas[i - 1][1]).w + 2
    ?i < paginas.Count() - 1
      var texto = " " + paginas[i + 1][0] + " ► "
      ?x + string.Size(texto) > largura
        x = 0
        y = y + 2
      Acao(folha, texto, math.Max(x, largura - string.Size(texto)), y, CLARO, "ir", paginas[i + 1][1])
    y = y + 2
    y = y + Texto(folha, "[link=" + REPO + "/blob/main/docs/manual/" + Pasta() + pagina + ".md][color=#5fafff]" + txt.T("no_github") + "[/color][/link]", 0, y, largura, APAGADO)
  folha.h = y + 2
  MontarMenu()
  MontarTopo()
  ?string.Size(ancora_pedida) > 0
    RolarAte(ancora_pedida)

// ------------------------------------------------------------------ busca

// O índice cresce uma página por vez, para não travar a abertura do site.
func Indexar()
  ?a_indexar >= paginas.Count()
    return
  var p = paginas[a_indexar]
  a_indexar++
  var titulo = p[0]
  var ancora = ""
  var linhas = []
  var codigo = false
  for l : string.Split(file.Read("manual/" + Pasta() + p[1] + ".md"), md.NL)
    ?md.Comeca(l, "```")
      codigo = !codigo
    :?md.Comeca(l, "#") & !codigo
      var nivel = md.Nivel(l)
      ?nivel > 1
        Guardar(p[1], titulo, ancora, linhas)
      linhas = []
      var nome = md.SemMarcas(md.Aparar(md.Resto(l, nivel + 1)))
      ?nivel > 1
        titulo = p[0] + " › " + nome
        ancora = md.Ancora(nome)
    :?!md.Comeca(l, "<!--") & string.Size(l) > 0
      linhas.Add(md.Aparar(l))
  Guardar(p[1], titulo, ancora, linhas)

func Guardar(nome, titulo, ancora, linhas)
  var texto = md.Trocar(md.SemMarcas(string.Join(" ", linhas)), "| ", "")
  indice.Add([nome, titulo, ancora, md.Simples(titulo + " " + texto), texto])

func AbrirBusca()
  ?busca ! null
    return
  FecharIdiomas()
  busca = ui.AddPanel()
  busca.color = AMARELO
  busca.bg = FUNDO_MENU
  busca.style = 3
  busca.w = math.Min(76, screen.w - 2)
  busca.h = math.Min(24, screen.h - 4)
  busca.anchor = top_center
  busca.dock = top_center
  busca.y = 3
  campo = ui.AddInput()
  campo.placeholder = txt.T("dica_busca")
  campo.w = busca.w - 4
  campo.color = CLARO
  campo.hcolor = AZUL
  campo.SetChanged(Procurar)
  campo.SetSubmitted(EscolherAchado)
  md.Por(busca, campo, 2, 1)
  lista = ui.AddList()
  lista.w = busca.w - 4
  lista.h = busca.h - 6
  lista.color = #b0b0bc
  lista.scolor = AMARELO
  lista.sbg = DESTAQUE
  lista.items = []
  lista.SetChanged(EscolherAchado)
  md.Por(busca, lista, 2, 4)
  var fechar = Botao(busca, " × ", busca.w - 5, 0, CLARO)
  fechar.bg = FUNDO_MENU
  fechar.SetPressed(FecharBusca)
  contagem = ui.AddText(txt.T("esc_fecha"))
  contagem.color = APAGADO
  contagem.h = 1
  md.Por(busca, contagem, 2, busca.h - 2)
  campo.focused = true

func FecharBusca()
  ?busca ! null
    busca.Recycle()
    busca = null

func Procurar(c, texto)
  var itens = []
  achados = []
  var palavras = string.Split(md.Simples(texto), " ", true)
  ?palavras.Count() > 0
    // Primeiro as seções com a busca no título, depois as outras.
    for passo = 1 .. 2
      for s : indice
        var todas = true
        var no_titulo = true
        var titulo = md.Simples(s[1])
        for p : palavras
          ?string.IndexOf(s[3], p) < 0
            todas = false
            break
          ?string.IndexOf(titulo, p) < 0
            no_titulo = false
        ?todas & ((passo = 1 & no_titulo) | (passo = 2 & !no_titulo))
          ?achados.Count() < 60
            achados.Add(s)
            itens.Add(md.Cru(s[1]) + Trecho(s, palavras[0]))
  lista.items = itens
  lista.selected = 0
  lista.scrollY = 0
  ?string.Size(texto) = 0
    contagem.text = txt.T("esc_fecha")
  :?itens.Count() = 0
    contagem.text = txt.T("nada")
  :
    contagem.text = txt.T("resultados") + itens.Count()
    ?busca.w > 56
      contagem.text = contagem.text + txt.T("teclas_busca")

// Um pedaço do texto em volta da palavra achada.
func Trecho(s, palavra)
  var livre = lista.w - string.Size(s[1]) - 5
  var onde = string.IndexOf(md.Simples(s[4]), palavra)
  ?livre < 12 | onde < 0
    return ""
  var de = math.Max(0, onde - 8)
  var tamanho = math.Min(livre, string.Size(s[4]) - de)
  return "  [color=#606070]" + md.Cru(string.Sub(s[4], de, tamanho)) + "[/color]"

func EscolherAchado()
  ?achados.Count() = 0
    return
  var a = achados[math.Clamp(lista.selected, 0, achados.Count() - 1)]
  Ir(a[0], a[2])

// ---------------------------------------------------------------- teclado

func Teclas()
  ?busca ! null
    ?keyboard.Pressed(escape)
      FecharBusca()
    ?achados.Count() > 0
      ?keyboard.Pressed(down)
        lista.selected = math.Min(lista.selected + 1, achados.Count() - 1)
      ?keyboard.Pressed(up)
        lista.selected = math.Max(lista.selected - 1, 0)
      ?lista.selected >= lista.scrollY + lista.h
        lista.scrollY = lista.selected - lista.h + 1
      ?lista.selected < lista.scrollY
        lista.scrollY = lista.selected
    return
  ?ui.typing
    return
  ?keyboard.Pressed(escape)
    FecharIdiomas()
  ?string.IndexOf(keyboard.text, "/") >= 0
    AbrirBusca()
    return
  ?keyboard.Down(down) | keyboard.Down(s)
    rolagem.scrollY = rolagem.scrollY + 1
  ?keyboard.Down(up) | keyboard.Down(w)
    rolagem.scrollY = math.Max(0, rolagem.scrollY - 1)
  ?keyboard.Pressed(pagedown) | keyboard.Pressed(space)
    rolagem.scrollY = rolagem.scrollY + rolagem.h - 3
  ?keyboard.Pressed(pageup)
    rolagem.scrollY = math.Max(0, rolagem.scrollY - rolagem.h + 3)
  ?keyboard.Pressed(home)
    rolagem.scrollY = 0
  ?keyboard.Pressed(end)
    rolagem.scrollY = rolagem.maxScroll
  ?keyboard.Pressed(right)
    Vizinha(1)
  ?keyboard.Pressed(left)
    Vizinha(-1)
  ?keyboard.Pressed(m) & !TemMenuFixo()
    AlternarMenu()

// Cortina: a página aparece de cima para baixo, atrás de uma faixa.
func Cortina()
  var t = time - chegada
  ?!animado | t > 9 | screen.h < 10
    return
  var x = 0
  ?TemMenuFixo()
    x = MENU_W
  var y = 2 + t * screen.h / 9
  var w = screen.w - x - 1
  >`@x@,@y@,#ffd75f,@md.Repetir("▀", w)@
  >`@x@,@y + 1@,#7a6530,@md.Repetir("▒", w)@
  ?y + 2 < screen.h
    for k = y + 2 .. screen.h - 1
      >`@x@,@k@,@md.Repetir(" ", w)@

// ------------------------------------------------------------ cada frame

?loc.begin
  config.zoom = storage.Get("zoom", 1)
  md.AoClicar(Clicou)
  md.AoComentar(Comentario)
  md.AoCodigo(DepoisDoCodigo)

?screen.w ! largura_tela | screen.h ! altura_tela
  // A janela mudou de tamanho: tudo é refeito na medida nova.
  posicao = 0
  ?rolagem ! null
    posicao = rolagem.scrollY
  largura_tela = screen.w
  altura_tela = screen.h
  ?caminho = null
    Abrir(web.path)
  :
    // Volta para a mesma seção: na largura nova, as linhas são outras.
    ancora_pedida = ""
    secao = ["", 0]
    ?string.Size(pagina) > 0
      for t : md.Titulos()
        ?t[1] + 2 <= posicao
          secao = [t[0], posicao - t[1] - 2]
    Montar()
    ?string.Size(secao[0]) > 0
      posicao = md.Posicao(secao[0]) + 2 + secao[1]
    rolagem.scrollY = posicao

// Voltar e avançar do navegador.
?!string.Equals(web.path, caminho)
  Abrir(web.path)

Teclas()
// Os jogos esperam o clique, com a primeira tela à mostra.
?time - chegada > 6
  for j : jogos
    j.paused = !j.focused
?time % 2 = 0
  Indexar()
Cortina()

?time < recado_ate
  var rx = 0
  rx = math.Max(0, (screen.w - string.Size(recado) - 4) / 2)
  >`@rx@,@screen.h - 2@,#ffd75f,[ @recado@ ]
