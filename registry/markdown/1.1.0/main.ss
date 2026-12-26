// markdown 1.1.0 - lê Markdown e monta a página com componentes da ui.
//
//   var md = import markdown
//   var area
//   ?loc.begin
//     area = ui.AddScroll()
//     area.w = screen.w
//     area.h = screen.h
//     md.Montar(area, md.Ler(file.Read("guia.md")), screen.w - 2)
//
// Entende títulos, parágrafos, listas (com níveis), citações e avisos do
// GitHub (> [!NOTE]), tabelas, blocos de código com cores, linhas (---),
// comentários (<!-- -->), **negrito**, *itálico*, `código` e links.

// Cores: mude antes de chamar Montar, como em md.cor_link = #ff8800
var cor_texto = #c8c8d0
var cor_titulo = #ffd75f
var cor_subtitulo = #7fd7ff
var cor_forte = #ffffff
var cor_enfase = #d7afff
var cor_codigo = #a8e08a
var cor_link = #5fafff
var cor_apagada = #707080
var cor_borda = #44445a
var fundo_codigo = #16161f
var cor_palavra = #ff87af
var cor_funcao = #7fd7ff
var cor_string = #e6c07b
var cor_numero = #d7afff
var cor_comentario = #70808a

// A quebra de linha e as aspas não têm escape na linguagem: um bloco ascii
// de duas linhas vazias vale uma quebra, e as aspas cabem num bloco.
var NL = ascii


asciiend
var ASPAS = ascii
"
asciiend
var LETRAS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_áàâãéêíóôõúçÁÀÂÃÉÊÍÓÔÕÚÇñüÑÜабвгдежзийклмнопрстуфхцчшщъыьэюяёАБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯЁ"
var DIGITOS = "0123456789"
var PALAVRAS_SS = ["var", "func", "return", "for", "break", "continue", "import", "new", "this", "true", "false", "null"]
var PALAVRAS_LUA = ["local", "function", "end", "return", "if", "then", "else", "elseif", "for", "in", "do", "while", "repeat", "until", "true", "false", "nil", "and", "or", "not"]
// string.ToLower só muda letras sem acento.
var MAIUSCULAS = "ÁÀÂÃÉÊÍÓÔÕÚÇÑÜАБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯЁ"
var MINUSCULAS = "áàâãéêíóôõúçñüабвгдежзийклмнопрстуфхцчшщъыьэюяё"
var ACENTOS = [["á", "a"], ["à", "a"], ["â", "a"], ["ã", "a"], ["é", "e"], ["ê", "e"], ["í", "i"], ["ó", "o"], ["ô", "o"], ["õ", "o"], ["ú", "u"], ["ü", "u"], ["ç", "c"], ["ñ", "n"], ["ё", "е"]]

// Os títulos dos avisos (> [!TIP]), para páginas em outro idioma: dica, atenção,
// importante e nota.
var avisos = ["DICA", "ATENÇÃO", "IMPORTANTE", "NOTA"]

var ao_clicar = null
var ao_comentar = null
var ao_codigo = null
var posicoes = []

// f(texto, destino): um link foi clicado.
func AoClicar(f)
  ao_clicar = f

// f(painel, comentario, y, largura): desenha algo no lugar de um comentário
// <!-- ... --> e devolve a altura usada.
func AoComentar(f)
  ao_comentar = f

// f(painel, bloco, y, largura): chamada depois de cada bloco de código, com
// o y logo abaixo dele; devolve a altura que acrescentou.
func AoCodigo(f)
  ao_codigo = f

// ------------------------------------------------------------------ texto

func Comeca(s, p)
  ?string.Size(s) < string.Size(p)
    return false
  return string.Equals(string.Sub(s, 0, string.Size(p)), p)

func Resto(s, i)
  ?i >= string.Size(s)
    return ""
  return string.Sub(s, i)

func Trocar(s, a, b)
  ?string.IndexOf(s, a) < 0
    return s
  return string.Join(b, string.Split(s, a))

// Quantos espaços há no começo.
func Recuo(s)
  var n = string.Size(s)
  ?n = 0
    return 0
  for i = 0 .. n - 1
    ?!string.Equals(string.Sub(s, i, 1), " ")
      return i
  return n

func Aparar(s)
  s = Resto(s, Recuo(s))
  var n = string.Size(s)
  ?n = 0
    return ""
  for i = n - 1 .. 0
    ?!string.Equals(string.Sub(s, i, 1), " ")
      return string.Sub(s, 0, i + 1)
  return ""

func Minusculas(s)
  for i = 0 .. string.Size(MAIUSCULAS) - 1
    s = Trocar(s, string.Sub(MAIUSCULAS, i, 1), string.Sub(MINUSCULAS, i, 1))
  return string.ToLower(s)

// Minúsculas sem acento, para buscas.
func Simples(s)
  s = Minusculas(s)
  for par : ACENTOS
    s = Trocar(s, par[0], par[1])
  return s

// O nome da seção no endereço, como o GitHub faz: "Os 3 laços" -> "os-3-laços".
func Ancora(titulo)
  var r = ""
  var minusculas = Minusculas(titulo)
  ?string.Size(minusculas) = 0
    return ""
  for i = 0 .. string.Size(minusculas) - 1
    var c = string.Sub(minusculas, i, 1)
    ?string.Equals(c, " ")
      r = r + "-"
    :?string.IndexOf(LETRAS, c) >= 0 | string.IndexOf(DIGITOS, c) >= 0 | string.Equals(c, "-")
      r = r + c
  return r

// Texto que o componente deve mostrar como está, sem ler [color] nem \n.
func Cru(s)
  ?string.IndexOf(s, "[") < 0 & string.IndexOf(s, "\n") < 0
    return s
  return "[raw=" + string.Size(s) + "]" + s

func Cor(cor, s)
  return "[color=" + cor + "]" + s + "[/color]"

// ------------------------------------------------- texto dentro da linha

// A posição do próximo caractere especial a partir de i, ou -1.
func Especial(s, i)
  var menor = -1
  for c : ["`", "*", "_", "[", "!", "<", "\"]
    var p = string.IndexOf(s, c, i)
    ?p >= 0 & (menor < 0 | p < menor)
      menor = p
  return menor

func EhLetra(s, i)
  ?i < 0 | i >= string.Size(s)
    return false
  var c = string.Sub(s, i, 1)
  return string.IndexOf(LETRAS, c) >= 0 | string.IndexOf(DIGITOS, c) >= 0

// Markdown de uma linha -> texto com as marcas da ui ([color], [link]...).
func Linha(s)
  var r = ""
  var n = string.Size(s)
  var i = 0
  for volta = 1 .. n + 1
    ?i >= n
      break
    var p = Especial(s, i)
    ?p < 0
      r = r + Cru(Resto(s, i))
      break
    ?p > i
      r = r + Cru(string.Sub(s, i, p - i))
    i = p
    var c = string.Sub(s, i, 1)
    var usado = 0
    ?string.Equals(c, "\")
      ?i + 1 < n & string.IndexOf("\`*_{}[]()#+-.!|<>~", string.Sub(s, i + 1, 1)) >= 0
        r = r + Cru(string.Sub(s, i + 1, 1))
        usado = 2
    :?string.Equals(c, "`")
      var marca = "`"
      ?Comeca(Resto(s, i), "``")
        marca = "``"
      var m = string.Size(marca)
      var fim = -1
      ?i + m < n
        fim = string.IndexOf(s, marca, i + m)
      ?fim > 0
        var dentro = string.Sub(s, i + m, fim - i - m)
        ?m = 2
          dentro = Aparar(dentro)
        r = r + "[bg=" + fundo_codigo + "]" + Cor(cor_codigo, Cru(dentro)) + "[/bg]"
        usado = fim + m - i
    :?string.Equals(c, "*") | string.Equals(c, "_")
      var dois = c + c
      var fecha = -1
      ?Comeca(Resto(s, i), dois) & i + 2 < n
        fecha = string.IndexOf(s, dois, i + 2)
        ?fecha > i + 2
          r = r + Cor(cor_forte, Linha(string.Sub(s, i + 2, fecha - i - 2)))
          usado = fecha + 2 - i
      // Um _ no meio de uma palavra (nome_assim) não é marca.
      :?i + 1 < n & !string.Equals(string.Sub(s, i + 1, 1), " ") & (string.Equals(c, "*") | !EhLetra(s, i - 1))
        fecha = string.IndexOf(s, c, i + 1)
        ?fecha > i + 1 & (string.Equals(c, "*") | !EhLetra(s, fecha + 1))
          r = r + Cor(cor_enfase, Linha(string.Sub(s, i + 1, fecha - i - 1)))
          usado = fecha + 1 - i
    :?string.Equals(c, "[") | (string.Equals(c, "!") & Comeca(Resto(s, i), "!["))
      var abre = i + 1
      ?string.Equals(c, "!")
        abre = i + 2
      var meio = string.IndexOf(s, "](", abre)
      ?meio >= 0
        var final = string.IndexOf(s, ")", meio)
        ?final > 0
          var destino = string.Sub(s, meio + 2, final - meio - 2)
          r = r + "[link=" + destino + "]" + Cor(cor_link, Linha(string.Sub(s, abre, meio - abre))) + "[/link]"
          usado = final + 1 - i
    :?string.Equals(c, "<") & Comeca(Resto(s, i), "<http")
      var fecho = string.IndexOf(s, ">", i)
      ?fecho > 0
        var url = string.Sub(s, i + 1, fecho - i - 1)
        r = r + "[link=" + url + "]" + Cor(cor_link, url) + "[/link]"
        usado = fecho + 1 - i
    ?usado = 0
      r = r + Cru(c)
      usado = 1
    i = i + usado
  return r

// O mesmo texto sem as marcas do Markdown, para menus e buscas.
func SemMarcas(s)
  var r = Trocar(Trocar(s, "`", ""), "**", "")
  for volta = 1 .. 20
    var meio = string.IndexOf(r, "](")
    ?meio < 0
      return r
    var fim = string.IndexOf(r, ")", meio)
    var abre = string.IndexOf(r, "[")
    ?fim < 0 | abre < 0 | abre > meio
      return r
    r = string.Sub(r, 0, abre) + string.Sub(r, abre + 1, meio - abre - 1) + Resto(r, fim + 1)
  return r

// ----------------------------------------------------------------- blocos

// [recuo, marcador, texto] de um item de lista, ou null.
func ItemDeLista(l)
  var recuo = Recuo(l)
  var s = Resto(l, recuo)
  ?Comeca(s, "- ") | Comeca(s, "* ") | Comeca(s, "+ ")
    return [recuo, "•", Resto(s, 2)]
  var ponto = string.IndexOf(s, ". ")
  ?ponto > 0 & ponto < 4
    for i = 0 .. ponto - 1
      ?string.IndexOf(DIGITOS, string.Sub(s, i, 1)) < 0
        return null
    return [recuo, string.Sub(s, 0, ponto + 1), Resto(s, ponto + 2)]
  return null

func Nivel(l)
  for n = 6 .. 1
    ?Comeca(l, string.Sub("######", 0, n) + " ")
      return n
  return 0

func EhRegra(l)
  var s = Trocar(l, " ", "")
  return string.Equals(s, "---") | string.Equals(s, "***") | string.Equals(s, "___")

// A linha começa um bloco novo (e termina o parágrafo de antes)?
func AbreBloco(l)
  var s = Aparar(l)
  return string.Size(s) = 0 | Nivel(s) > 0 | Comeca(s, "```") | Comeca(s, ">") | Comeca(s, "<!--") | EhRegra(s) | ItemDeLista(l) ! null

func Celulas(l)
  var s = Aparar(Trocar(l, "\|", "¦"))
  s = Resto(s, 1)
  var n = string.Size(s)
  ?n > 0 & string.Equals(string.Sub(s, math.Max(0, n - 1), 1), "|")
    s = string.Sub(s, 0, n - 1)
  var r = []
  for c : string.Split(s, "|")
    r.Add(Aparar(Trocar(c, "¦", "|")))
  return r

// Lê um texto em Markdown e devolve a lista de blocos:
//   [titulo, nível, texto, âncora]   [paragrafo, texto]   [regra]
//   [lista, [[recuo, marcador, texto], ...]]   [citacao, texto, aviso]
//   [codigo, linguagem, texto, opções]   [tabela, linhas]
//   [comentario, texto]
// As opções são o que vier depois da linguagem: ```lua exemplo
func Ler(fonte)
  var linhas = string.Split(fonte, NL)
  var total = linhas.Count()
  var blocos = []
  var i = 0
  for volta = 1 .. total + 1
    ?i >= total
      break
    var l = linhas[i]
    var s = Aparar(l)
    var texto = ""
    var partes = []
    ?string.Size(s) = 0
      i++
    :?Comeca(s, "```")
      var linguagem = Aparar(Resto(s, 3))
      var opcoes = ""
      var espaco = string.IndexOf(linguagem, " ")
      ?espaco > 0
        opcoes = Aparar(Resto(linguagem, espaco))
        linguagem = string.Sub(linguagem, 0, espaco)
      i++
      for v2 = i .. total
        ?i >= total
          break
        ?Comeca(Aparar(linhas[i]), "```")
          break
        partes.Add(linhas[i])
        i++
      i++
      blocos.Add(["codigo", linguagem, string.Join(NL, partes), opcoes])
    :?Comeca(s, "<!--")
      for v3 = i .. total
        ?i >= total
          break
        partes.Add(linhas[i])
        i++
        ?string.IndexOf(partes[partes.Count() - 1], "-->") >= 0
          break
      texto = string.Join(" ", partes)
      texto = Trocar(Trocar(texto, "<!--", ""), "-->", "")
      blocos.Add(["comentario", Aparar(texto)])
    :?Nivel(s) > 0
      var nivel = Nivel(s)
      texto = Aparar(Resto(s, nivel + 1))
      blocos.Add(["titulo", nivel, texto, Ancora(SemMarcas(texto))])
      i++
    :?EhRegra(s)
      blocos.Add(["regra"])
      i++
    :?Comeca(s, ">")
      var aviso = ""
      for v4 = i .. total
        ?i >= total
          break
        var q = Aparar(linhas[i])
        ?!Comeca(q, ">")
          break
        q = Aparar(Resto(q, 1))
        ?Comeca(q, "[!") & string.IndexOf(q, "]") > 2
          aviso = string.Sub(q, 2, string.IndexOf(q, "]") - 2)
        :?string.Size(q) = 0
          partes.Add(NL + NL)
        :
          partes.Add(q)
        i++
      blocos.Add(["citacao", string.Join(" ", partes), aviso])
    :?ItemDeLista(l) ! null
      var itens = []
      for v5 = i .. total
        ?i >= total
          break
        var item = ItemDeLista(linhas[i])
        ?item ! null
          itens.Add(item)
        :
          ?AbreBloco(linhas[i])
            break
          item = itens[itens.Count() - 1]
          item.Emplace(2, item[2] + " " + Aparar(linhas[i]))
        i++
      blocos.Add(["lista", itens])
    :?Comeca(s, "|") & i + 1 < total & Comeca(Aparar(linhas[math.Min(i + 1, total - 1)]), "|") & string.IndexOf(linhas[math.Min(i + 1, total - 1)], "--") >= 0
      var tabela = [Celulas(s)]
      i = i + 2
      for v6 = i .. total
        ?i >= total
          break
        ?!Comeca(Aparar(linhas[i]), "|")
          break
        tabela.Add(Celulas(linhas[i]))
        i++
      blocos.Add(["tabela", tabela])
    :
      partes.Add(s)
      i++
      for v7 = i .. total
        ?i >= total
          break
        ?AbreBloco(linhas[i])
          break
        partes.Add(Aparar(linhas[i]))
        i++
      blocos.Add(["paragrafo", string.Join(" ", partes)])
  return blocos

// ------------------------------------------------------- cores do código

// Uma linha de código com as marcas de cor. linguagem: stonescript, lua, sh.
func Realce(l, linguagem)
  var ss = string.Equals(linguagem, "stonescript")
  var lua_ = string.Equals(linguagem, "lua")
  ?!ss & !lua_ & !string.Equals(linguagem, "sh")
    return Cru(l)
  var comentario = "//"
  var palavras = PALAVRAS_SS
  ?lua_
    comentario = "--"
    palavras = PALAVRAS_LUA
  :?!ss
    comentario = "# "
    palavras = []
  var n = string.Size(l)
  var r = ""
  var solto = ""
  var i = 0
  var recuo = Recuo(l)
  for volta = 1 .. n + 1
    ?i >= n
      break
    var c = string.Sub(l, i, 1)
    var pedaco = ""
    var cor = ""
    ?Comeca(Resto(l, i), comentario)
      pedaco = Resto(l, i)
      cor = cor_comentario
    :?string.Equals(c, ASPAS)
      var fim = -1
      ?i + 1 < n
        fim = string.IndexOf(l, ASPAS, i + 1)
      ?fim < 0
        fim = n - 1
      pedaco = string.Sub(l, i, fim - i + 1)
      cor = cor_string
    :?ss & i = recuo & string.Equals(c, ">")
      pedaco = Resto(l, i)
      cor = cor_string
    :?ss & i = recuo & (string.Equals(c, "?") | string.Equals(c, ":"))
      pedaco = c
      cor = cor_palavra
    :?string.IndexOf(LETRAS, c) >= 0 | (ss & string.Equals(c, "#"))
      var j = i + 1
      for v = j .. n
        ?j >= n
          break
        var d = string.Sub(l, j, 1)
        ?string.IndexOf(LETRAS, d) < 0 & string.IndexOf(DIGITOS, d) < 0
          break
        j++
      pedaco = string.Sub(l, i, j - i)
      ?string.Equals(c, "#")
        cor = cor_string
      :?palavras.Contains(pedaco) | (ss & Comeca(pedaco, "ascii"))
        cor = cor_palavra
      :?j < n
        ?string.Equals(string.Sub(l, j, 1), "(")
          cor = cor_funcao
    :?(ss | lua_) & string.IndexOf(DIGITOS, c) >= 0
      pedaco = c
      cor = cor_numero
    ?string.Size(pedaco) = 0
      pedaco = c
    ?string.Size(cor) > 0
      r = r + Cru(solto) + Cor(cor, Cru(pedaco))
      solto = ""
    :
      solto = solto + pedaco
    i = i + string.Size(pedaco)
  return r + Cru(solto)

func Codigo(texto, linguagem)
  var r = []
  for l : string.Split(texto, NL)
    r.Add(Realce(l, linguagem))
  return string.Join(NL, r)

// ---------------------------------------------------------------- página

func Por(painel, c, x, y)
  c.anchor = top_left
  c.dock = top_left
  c.x = x
  c.y = y
  painel.Add(c)
  return c

// Um texto com marcas em (x, y), quebrado na largura. Devolve a altura.
func Texto(painel, marcado, x, y, largura, cor)
  var t = ui.AddText(marcado)
  t.color = cor
  t.w = math.Max(4, largura)
  ?ao_clicar ! null
    t.SetLinked(ao_clicar)
  Por(painel, t, x, y)
  return t.Fit()

func Fio(painel, x, y, largura, c, cor)
  var t = ui.AddText(Repetir(c, largura))
  t.color = cor
  t.h = 1
  Por(painel, t, x, y)

func Repetir(c, n)
  var r = ""
  ?n > 0
    for i = 1 .. n
      r = r + c
  return r

func Aviso(tipo)
  ?tipo = tip
    return [avisos[0], #87d787]
  ?tipo = warning | tipo = caution
    return [avisos[1], #ff875f]
  ?tipo = important
    return [avisos[2], #d7afff]
  return [avisos[3], #7fd7ff]

// Põe os blocos de Ler() no painel, com a largura dada em colunas, a partir
// do topo. Devolve a altura total. Depois, Posicao(ancora) diz onde ficou
// cada título.
func Montar(painel, blocos, largura)
  var y = 0
  posicoes = []
  for b : blocos
    var tipo = b[0]
    var h = 0
    ?tipo = "titulo"
      ?b[1] = 1
        h = Texto(painel, Linha(b[2]), 0, y, largura, cor_titulo)
        Fio(painel, 0, y + h, largura, "═", cor_borda)
        posicoes.Add([b[3], y, b[1], SemMarcas(b[2])])
        h++
      :
        ?y > 0
          y++
        posicoes.Add([b[3], y, b[1], SemMarcas(b[2])])
        ?b[1] = 2
          h = Texto(painel, Linha(b[2]), 0, y, largura, cor_subtitulo)
          Fio(painel, 0, y + h, largura, "─", cor_borda)
          h++
        :
          h = Texto(painel, "▸ " + Linha(b[2]), 0, y, largura, cor_subtitulo)
          h = h - 1
      y = y + h + 1
    :?tipo = "paragrafo"
      y = y + Texto(painel, Linha(b[1]), 0, y, largura, cor_texto) + 1
    :?tipo = "lista"
      for item : b[1]
        var x = math.Min(item[0], 8) + 1
        Texto(painel, item[1], x, y, 4, cor_titulo)
        x = x + string.Size(item[1]) + 1
        y = y + Texto(painel, Linha(item[2]), x, y, largura - x, cor_texto)
      y++
    :?tipo = "citacao"
      var cor = cor_apagada
      var inicio = y
      ?string.Size(b[2]) > 0
        var aviso = Aviso(b[2])
        cor = aviso[1]
        y = y + Texto(painel, aviso[0], 2, y, largura - 2, cor)
      y = y + Texto(painel, Linha(b[1]), 2, y, largura - 2, cor_texto)
      for k = inicio .. y - 1
        Texto(painel, "▌", 0, k, 4, cor)
      y++
    :?tipo = "codigo"
      var caixa = ui.AddPanel()
      caixa.style = 0
      caixa.bg = fundo_codigo
      caixa.w = largura
      Por(painel, caixa, 0, y)
      h = Texto(caixa, Codigo(b[2], b[1]), 2, 1, largura - 4, cor_texto) + 2
      caixa.h = h
      y = y + h
      ?ao_codigo ! null
        y = y + ao_codigo(painel, b, y, largura)
      y++
    :?tipo = "tabela"
      var linhas = []
      for linha : b[1]
        var celulas = []
        for c : linha
          celulas.Add(Linha(c))
        linhas.Add(celulas)
      var t = ui.AddTable()
      t.rows = linhas
      t.color = cor_texto
      t.hcolor = cor_titulo
      t.bcolor = cor_borda
      ?t.w > largura
        t.w = largura
      ?ao_clicar ! null
        t.SetLinked(ao_clicar)
      Por(painel, t, 0, y)
      y = y + t.Fit() + 1
    :?tipo = "regra"
      Fio(painel, 0, y, largura, "─", cor_borda)
      y = y + 2
    :?tipo = "comentario" & ao_comentar ! null
      h = ao_comentar(painel, b[1], y, largura)
      ?h > 0
        y = y + h + 1
  return y

// Linha em que o título com essa âncora ficou, ou -1.
func Posicao(ancora)
  for p : posicoes
    ?string.Equals(p[0], ancora)
      return p[1]
  return -1

// [[âncora, y, nível, texto], ...] da última página montada.
func Titulos()
  return posicoes
