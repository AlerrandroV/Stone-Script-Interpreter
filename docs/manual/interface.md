# Componentes de interface

<!-- arte: interface 7 -->

A `ui` monta telas com componentes: painéis, botões, listas, campos de texto.
Ela segue a `ui` do Stone Story e acrescenta o que faltava para programas
maiores, como rolagem e tabelas. Funciona no terminal, na janela, no Android e
no navegador.

## O primeiro botão

```stonescript rodar 40x8
var cliques = 0
var texto

func AoClicar(b)
  cliques++
  texto.text = "Cliques: " + cliques

?loc.begin
  texto = ui.AddText("Clique no botão")
  texto.h = 1
  texto.y = -2
  var b = ui.AddButton()
  b.text = "Clique"
  b.h = 3
  b.y = 1
  b.SetPressed(AoClicar)
```

Três diferenças em relação aos [prints](desenho.md):

- os componentes são criados **uma vez**, em `?loc.begin`, e ficam na tela;
- para mudar algo, mude a propriedade: `texto.text = "…"`;
- quem avisa do clique é uma [função](funcoes.md#funções-como-valores).

`ui.Clear()` apaga tudo, e `c.Recycle()` apaga um componente.

## Posição

`dock` escolhe um ponto do pai, `anchor` escolhe um ponto do próprio componente,
e os dois ficam juntos. Quase sempre os dois têm o mesmo valor. `x` e `y` deslocam a partir daí.

```stonescript rodar 40x9
?loc.begin
  for lugar : [top_left, top_right, center_center, bottom_left, bottom_right]
    var t = null
    t = ui.AddText(lugar)
    t.h = 1
    t.anchor = lugar
    t.dock = lugar
```

Os nove pontos são `top_left`, `top_center`, `top_right`, `center_left`,
`center_center` (o padrão), `center_right`, `bottom_left`, `bottom_center` e
`bottom_right`.

## Painéis

Um painel junta componentes. Mova o painel, e tudo vai junto:

```stonescript rodar 40x9
var painel
?loc.begin
  painel = ui.AddPanel()
  painel.w = 24
  painel.h = 6
  painel.style = 3
  painel.color = #7fd7ff
  var t = ui.AddText("Dentro do painel")
  t.Fit()
  painel.Add(t)
painel.x = math.RoundToInt(math.Sin(time * 0.05) * 7)
```

Um texto nasce com 5 linhas de altura, como no jogo original. `t.Fit()` deixa
a altura do tamanho do texto, o que ajuda a centralizar.

`clip = true` corta o que sai do painel, e `bg` pinta o fundo.

## Texto com cores e links

```stonescript rodar 40x5
var aviso = ""
func Abrir(t, destino)
  aviso = "clicou em " + destino
?loc.begin
  var t = ui.AddText("Um [color=#ffd75f]dourado[/color] e um [link=casa][color=#7fd7ff]link[/color][/link]")
  t.SetLinked(Abrir)
>`0,4,#gray,@aviso@
```

| Marca | Efeito |
|---|---|
| `[color=#cor]…[/color]` | cor da letra |
| `[bg=#cor]…[/bg]` | cor do fundo |
| `[link=destino]…[/link]` | clicável; chama a função de `SetLinked` |
| `[raw=N]` | mostra os próximos N caracteres como estão |

## Listas, abas e campos

```stonescript rodar 40x11
var lista
var nomes = [maçã, banana, uva, laranja, limão, manga, figo]

func Filtrar(campo, texto)
  var achados = []
  for n : nomes
    ?string.IndexOf(n, texto) >= 0
      achados.Add(n)
  lista.items = achados

?loc.begin
  var campo = ui.AddInput()
  campo.placeholder = "Filtrar frutas"
  campo.w = 24
  campo.y = -4
  campo.SetChanged(Filtrar)
  lista = ui.AddList()
  lista.w = 24
  lista.h = 5
  lista.y = 1
  lista.items = nomes
```

Clique no campo para digitar. `ui.typing` diz se algum campo está com o
teclado, para o jogo não reagir às letras digitadas. No celular, o toque no
campo abre o teclado da tela.

## Tabelas

```stonescript rodar 40x8
?loc.begin
  var t = ui.AddTable()
  t.rows = [["Nome", "Pontos"], ["Ana", 120], ["Beto", 95]]
```

A primeira linha é o cabeçalho. Para mudar os dados, atribua `rows` de novo.

## Rolagem

`ui.AddScroll()` é um painel que rola com a roda do mouse, com o dedo ou pela
barra. O conteúdo pode ser mais alto que ele:

```stonescript rodar 40x8
?loc.begin
  var r = ui.AddScroll()
  r.w = 30
  r.h = 7
  var y = 0
  for i = 1..20
    var t = null
    t = ui.AddText("Linha " + i)
    t.anchor = top_left
    t.dock = top_left
    t.y = y
    r.Add(t)
    y++
```

## Todos os componentes

Cada propriedade e função está na [Referência da ui](referencia-ui.md).
Animações e outros scripts dentro da tela estão em
[Animação e palcos](animacao.md).
