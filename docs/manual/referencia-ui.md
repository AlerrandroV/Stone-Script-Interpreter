# Referência da ui

Para começar, leia [Componentes de interface](interface.md). O que está marcado
com ◆ é só do `mindstone` e não existe na `ui` do Stone Story.

## ui

| Uso | Faz |
|---|---|
| `ui.root` | o painel que contém tudo |
| `ui.AddPanel()` | cria um [painel](#panel) |
| `ui.AddText([texto])` | cria um [texto](#text) |
| `ui.AddButton()` | cria um [botão](#button) |
| `ui.AddAnim(quadros)` | cria uma [animação](#anim) |
| `ui.AddCanvas()` | cria um [canvas](#canvas) |
| `ui.AddScroll()` ◆ | cria um painel com [rolagem](#scroll) |
| `ui.AddTable()` ◆ | cria uma [tabela](#table) |
| `ui.AddList()` ◆ | cria uma [lista](#list) |
| `ui.AddTabs()` ◆ | cria [abas](#tabs) |
| `ui.AddInput()` ◆ | cria um [campo de texto](#input) |
| `ui.AddStage([código])` ◆ | cria um [palco](#stage) |
| `ui.AddStyle(texto)` | cria um estilo de moldura e devolve o número |
| `ui.Clear()` | tira tudo da tela |
| `ui.typing` ◆ | `true` se um campo ou palco está com o teclado |

Todo componente nasce dentro de `ui.root`. `painel.Add(c)` o muda de lugar.

`ui.AddStyle` recebe 9 caracteres: a linha de cima, a do meio e a de baixo.

```stonescript rodar 40x7
var estilo = ui.AddStyle("*=*! !*=*")
?loc.begin
  var p = ui.AddPanel()
  p.style = estilo
  p.color = #ffd75f
```

## component

Todos os componentes têm:

| Propriedade | Padrão | Significado |
|---|---|---|
| `component.x`, `component.y` | 0 | deslocamento a partir do encaixe |
| `component.w`, `component.h` | 20 × 5 | tamanho; varia com o tipo |
| `component.dock` | `center_center` | ponto do pai onde encaixar |
| `component.anchor` | `center_center` | ponto do componente que encaixa ali |
| `component.dx`, `component.dy` | `center` | as duas partes do `dock` |
| `component.ax`, `component.ay` | `center` | as duas partes do `anchor` |
| `component.absoluteX`, `component.absoluteY` | | posição na tela (só leitura) |
| `component.parent` | | o painel que o contém (só leitura) |
| `component.visible` | `inherit` | `true`, `false` ou `inherit` (como o pai) |
| `component.bg` ◆ | `""` | cor de fundo |

`component.Recycle()` tira o componente da tela.

## panel

| Uso | Significado |
|---|---|
| `panel.color` | cor da moldura |
| `panel.style` | 1 a 8, os [estilos do draw.Box](desenho.md#estilos-de-moldura); negativo tem o centro transparente; 0 ◆ não tem moldura |
| `panel.clip` | `true` corta o que sai do painel |
| `panel.children` | lista dos componentes de dentro |
| `panel.Add(c, [posição])` | põe `c` no painel; a posição define a ordem do desenho |
| `panel.Remove(c)` | tira um componente, ou o de número dado |
| `panel.Clear()` | tira todos |

## scroll

Um painel ◆ com tudo do [panel](#panel), já com `clip` ligado e sem moldura.
Rola com a roda, arrastando com o dedo ou pela barra.

| Propriedade | Significado |
|---|---|
| `scroll.scrollY` | a primeira linha visível |
| `scroll.maxScroll` | o maior valor de `scrollY` (só leitura) |
| `scroll.contentH` | a altura do conteúdo (só leitura) |
| `scroll.bar` | mostra a barra |

## text

| Uso | Significado |
|---|---|
| `text.text` | o texto, com as [marcas](interface.md#texto-com-cores-e-links) |
| `text.color` | a cor |
| `text.align` | `left`, `center` ou `right` |
| `text.lines` | as linhas depois de quebradas, sem marcas (só leitura) |
| `text.wrap` ◆ | `true` quebra na largura |
| `text.Fit()` ◆ | ajusta `h` ao texto e devolve a altura |
| `text.SetLinked(f)` ◆ | chama `f(texto, destino)` ao clicar num link |

Sem um `w` definido, a largura é a da maior linha.

## button

| Uso | Significado |
|---|---|
| `button.text` | o que está escrito |
| `button.tcolor` | cor do texto |
| `button.bcolor` | cor da moldura |
| `button.hcolor` | cor de destaque |
| `button.style` | como em `panel.style`; com `h` menor que 3 não há moldura |
| `button.align` ◆ | `left`, `center` ou `right` |
| `button.hover` ◆ | `true` com o ponteiro em cima |
| `button.sound` | guardado, mas sem som |
| `button.SetPressed(f)` | chama `f(botão)` no clique |
| `button.SetDown(f)` | quando o botão é apertado |
| `button.SetUp(f)` | quando é solto em cima dele |

As funções de aviso podem ter menos parâmetros, ou nenhum.

## anim

Os quadros ficam num texto só, separados por uma linha `%%`. `#` é
transparente.

| Uso | Significado |
|---|---|
| `anim.color` | a cor |
| `anim.duration` | duração da volta, em frames |
| `anim.loop` | recomeça ao terminar |
| `anim.playOnStart` | começa sozinha |
| `anim.frame` | o quadro atual |
| `anim.playing`, `anim.paused` | o estado (só leitura) |
| `anim.flipX`, `anim.flipY` | espelha |
| `anim.pivotX`, `anim.pivotY` | ajuste fino da posição |
| `anim.gamePause` | aceito, sem efeito |
| `anim.Play()`, `anim.Pause()`, `anim.Stop()` | tocar, pausar, voltar ao começo |
| `anim.Load(quadros)` | troca os quadros |
| `anim.AddLayer(quadros)` | põe outra camada por cima, em sincronia, e a devolve |

## canvas

| Uso | Significado |
|---|---|
| `canvas.Set(letra)` | preenche tudo |
| `canvas.Set(x, y, letra)` | pinta uma célula |
| `canvas.Set(x, y, cor, letra)` | com a cor da letra |
| `canvas.Set(x, y, cor, fundo, letra)` | com as duas cores |
| `canvas.SetFG(cor)`, `canvas.SetFG(x, y, cor)` | só a cor da letra |
| `canvas.SetBG(cor)`, `canvas.SetBG(x, y, cor)` | só o fundo |
| `canvas.Get(x, y)` | a letra que está ali |
| `canvas.Print(x, y, cor, texto)` ◆ | escreve um texto |
| `canvas.Clear()` ◆ | apaga tudo |
| `canvas.blend` | como se mistura ao que está atrás: `opaque`, `multiply`, `divide`, `add`, `subtract` |

Pintar fora do canvas não faz nada.

## table

| Uso | Significado |
|---|---|
| `table.rows` | uma lista de linhas, cada uma uma lista de células |
| `table.header` | `true` destaca a primeira linha |
| `table.color`, `table.hcolor`, `table.bcolor` | cores do texto, do cabeçalho e das bordas |
| `table.lines` | as linhas desenhadas (só leitura) |
| `table.Fit()` | ajusta `h` e devolve a altura |
| `table.SetLinked(f)` | como em `text.SetLinked` |

Com um `w` menor que o conteúdo, as células quebram em várias linhas. Depois de
mudar os dados, atribua `rows` de novo.

## list

| Uso | Significado |
|---|---|
| `list.items` | lista de textos |
| `list.selected` | o número do item escolhido |
| `list.color`, `list.scolor`, `list.sbg` | cores do item, do escolhido e do fundo dele |
| `list.SetChanged(f)` | chama `f(lista, número)` ao escolher |
| `list.scrollY`, `list.maxScroll` | como em `scroll` |

## tabs

Como uma lista, deitada numa linha: `tabs.items`, `tabs.selected`,
`tabs.color`, `tabs.scolor`, `tabs.sbg` e `tabs.SetChanged(f)`.

```stonescript rodar 40x5
var abas
?loc.begin
  abas = ui.AddTabs()
  abas.items = [Mapa, Itens, Ajuda]
  abas.w = 30
  abas.y = -1
>`6,3,Aba @abas.selected@: @abas.items[abas.selected]@
```

## input

| Uso | Significado |
|---|---|
| `input.text` | o que está escrito |
| `input.placeholder` | a dica mostrada quando está vazio |
| `input.limit` | máximo de letras |
| `input.focused` | se está com o teclado; pode ser atribuído |
| `input.color`, `input.bcolor`, `input.hcolor` | cores do texto, da moldura e da moldura com foco |
| `input.style` | como em `panel.style` |
| `input.SetChanged(f)` | chama `f(campo, texto)` a cada mudança |
| `input.SetSubmitted(f)` | chama `f(campo, texto)` no Enter |

Esc tira o foco. No celular, no app ou no navegador, tocar no campo abre
o teclado.

## stage

Roda outro script dentro de um retângulo. Veja
[Palcos](animacao.md#palcos-uiaddstage).

| Uso | Significado |
|---|---|
| `stage.code` | o script; atribuir recomeça |
| `stage.paused` | congela |
| `stage.running` | se está rodando (só leitura) |
| `stage.error` | a última mensagem de erro, ou `""` (só leitura) |
| `stage.focused` | se está com o teclado; pode ser atribuído |
| `stage.Restart()` | recomeça do zero |
