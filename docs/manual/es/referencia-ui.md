# Referencia de ui

Para empezar, lee [Componentes de interfaz](interface.md). Lo marcado con ◆ es solo
de `mindstone` y no existe en el `ui` de Stone Story.

## ui

| Uso | Hace |
|---|---|
| `ui.root` | el panel que lo contiene todo |
| `ui.AddPanel()` | crea un [panel](#panel) |
| `ui.AddText([texto])` | crea un [texto](#text) |
| `ui.AddButton()` | crea un [botón](#button) |
| `ui.AddAnim(cuadros)` | crea una [animación](#anim) |
| `ui.AddCanvas()` | crea un [lienzo](#canvas) |
| `ui.AddScroll()` ◆ | crea un panel con [desplazamiento](#scroll) |
| `ui.AddTable()` ◆ | crea una [tabla](#table) |
| `ui.AddList()` ◆ | crea una [lista](#list) |
| `ui.AddTabs()` ◆ | crea [pestañas](#tabs) |
| `ui.AddInput()` ◆ | crea un [campo de texto](#input) |
| `ui.AddStage([codigo])` ◆ | crea un [escenario](#stage) |
| `ui.AddStyle(texto)` | crea un estilo de marco y devuelve su número |
| `ui.Clear()` | quita todo de la pantalla |
| `ui.typing` ◆ | `true` si un campo o un escenario tiene el teclado |

Todo componente nace dentro de `ui.root`. `panel.Add(c)` lo cambia de lugar.

`ui.AddStyle` recibe 9 caracteres: la línea de arriba, la del medio y la de abajo.

```stonescript rodar 40x7
var estilo = ui.AddStyle("*=*! !*=*")
?loc.begin
  var p = ui.AddPanel()
  p.style = estilo
  p.color = #ffd75f
```

## component

Todo componente tiene:

| Propiedad | Por defecto | Significado |
|---|---|---|
| `component.x`, `component.y` | 0 | desplazamiento desde donde está sujeto |
| `component.w`, `component.h` | 20 × 5 | tamaño; varía según el tipo |
| `component.dock` | `center_center` | punto del padre donde se sujeta |
| `component.anchor` | `center_center` | punto del componente que se sujeta allí |
| `component.dx`, `component.dy` | `center` | las dos partes de `dock` |
| `component.ax`, `component.ay` | `center` | las dos partes de `anchor` |
| `component.absoluteX`, `component.absoluteY` | | posición en la pantalla (solo lectura) |
| `component.parent` | | el panel que lo contiene (solo lectura) |
| `component.visible` | `inherit` | `true`, `false` o `inherit` (como el padre) |
| `component.bg` ◆ | `""` | color del fondo |

`component.Recycle()` quita el componente de la pantalla.

## panel

| Uso | Significado |
|---|---|
| `panel.color` | color del marco |
| `panel.style` | de 1 a 8, los [estilos de draw.Box](desenho.md#estilos-de-marco); uno negativo tiene el centro transparente; 0 ◆ no tiene marco |
| `panel.clip` | `true` corta lo que se sale del panel |
| `panel.children` | lista de los componentes de dentro |
| `panel.Add(c, [posicion])` | pone `c` en el panel; la posición define el orden de dibujo |
| `panel.Remove(c)` | quita un componente, o el de ese número |
| `panel.Clear()` | los quita todos |

## scroll

Un panel ◆ con todo lo de [panel](#panel), con `clip` ya activado y sin marco. Se
desplaza con la rueda, arrastrando con el dedo o con la barra.

| Propiedad | Significado |
|---|---|
| `scroll.scrollY` | la primera línea visible |
| `scroll.maxScroll` | el valor máximo de `scrollY` (solo lectura) |
| `scroll.contentH` | el alto del contenido (solo lectura) |
| `scroll.bar` | muestra la barra |

## text

| Uso | Significado |
|---|---|
| `text.text` | el texto, con sus [marcas](interface.md#texto-con-colores-y-enlaces) |
| `text.color` | el color |
| `text.align` | `left`, `center` o `right` |
| `text.lines` | las líneas después de partir, sin marcas (solo lectura) |
| `text.wrap` ◆ | `true` parte según el ancho |
| `text.Fit()` ◆ | ajusta `h` al texto y devuelve el alto |
| `text.SetLinked(f)` ◆ | llama a `f(texto, destino)` al pulsar un enlace |

Sin `w` definido, el ancho es el de la línea más larga.

## button

| Uso | Significado |
|---|---|
| `button.text` | lo que tiene escrito |
| `button.tcolor` | color del texto |
| `button.bcolor` | color del marco |
| `button.hcolor` | color del resaltado |
| `button.style` | como en `panel.style`; con `h` menor que 3 no hay marco |
| `button.align` ◆ | `left`, `center` o `right` |
| `button.hover` ◆ | `true` con el puntero encima |
| `button.sound` | se guarda, pero sin sonido |
| `button.SetPressed(f)` | llama a `f(boton)` con el clic |
| `button.SetDown(f)` | al pulsar |
| `button.SetUp(f)` | al soltar encima |

Las funciones que das pueden tener menos parámetros, o ninguno.

## anim

Los cuadros van en un solo texto, separados por una línea `%%`. `#` es
transparente.

| Uso | Significado |
|---|---|
| `anim.color` | el color |
| `anim.duration` | duración de la vuelta, en frames |
| `anim.loop` | vuelve a empezar al terminar |
| `anim.playOnStart` | empieza sola |
| `anim.frame` | el cuadro actual |
| `anim.playing`, `anim.paused` | el estado (solo lectura) |
| `anim.flipX`, `anim.flipY` | refleja |
| `anim.pivotX`, `anim.pivotY` | ajuste fino de la posición |
| `anim.gamePause` | se acepta, sin efecto |
| `anim.Play()`, `anim.Pause()`, `anim.Stop()` | reproducir, pausar, volver al inicio |
| `anim.Load(cuadros)` | cambia los cuadros |
| `anim.AddLayer(cuadros)` | pone otra capa encima, sincronizada, y la devuelve |

## canvas

| Uso | Significado |
|---|---|
| `canvas.Set(letra)` | lo llena todo |
| `canvas.Set(x, y, letra)` | pinta una celda |
| `canvas.Set(x, y, color, letra)` | con el color de la letra |
| `canvas.Set(x, y, color, fondo, letra)` | con los dos colores |
| `canvas.SetFG(color)`, `canvas.SetFG(x, y, color)` | solo el color de la letra |
| `canvas.SetBG(color)`, `canvas.SetBG(x, y, color)` | solo el fondo |
| `canvas.Get(x, y)` | la letra que hay ahí |
| `canvas.Print(x, y, color, texto)` ◆ | escribe un texto |
| `canvas.Clear()` ◆ | lo borra todo |
| `canvas.blend` | cómo se mezcla con lo de detrás: `opaque`, `multiply`, `divide`, `add`, `subtract` |

Pintar fuera del lienzo no hace nada.

## table

| Uso | Significado |
|---|---|
| `table.rows` | lista de filas, cada una una lista de celdas |
| `table.header` | `true` destaca la primera fila |
| `table.color`, `table.hcolor`, `table.bcolor` | colores del texto, de la cabecera y de los bordes |
| `table.lines` | las líneas dibujadas (solo lectura) |
| `table.Fit()` | ajusta `h` y devuelve el alto |
| `table.SetLinked(f)` | como en `text.SetLinked` |

Con un `w` menor que el contenido, las celdas se parten en varias líneas. Después
de cambiar los datos, asigna `rows` otra vez.

## list

| Uso | Significado |
|---|---|
| `list.items` | lista de textos |
| `list.selected` | el número del elemento elegido |
| `list.color`, `list.scolor`, `list.sbg` | colores del elemento, del elegido y de su fondo |
| `list.SetChanged(f)` | llama a `f(lista, numero)` al elegir |
| `list.scrollY`, `list.maxScroll` | como en `scroll` |

## tabs

Como una lista, tumbada en una línea: `tabs.items`, `tabs.selected`, `tabs.color`,
`tabs.scolor`, `tabs.sbg` y `tabs.SetChanged(f)`.

```stonescript rodar 40x5
var pestanas
?loc.begin
  pestanas = ui.AddTabs()
  pestanas.items = [Mapa, Objetos, Ayuda]
  pestanas.w = 30
  pestanas.y = -1
>`6,3,Pestaña @pestanas.selected@: @pestanas.items[pestanas.selected]@
```

## input

| Uso | Significado |
|---|---|
| `input.text` | lo que hay escrito |
| `input.placeholder` | la pista que se ve cuando está vacío |
| `input.limit` | número máximo de letras |
| `input.focused` | si tiene el teclado; se puede asignar |
| `input.color`, `input.bcolor`, `input.hcolor` | colores del texto, del marco y del marco con foco |
| `input.style` | como en `panel.style` |
| `input.SetChanged(f)` | llama a `f(campo, texto)` con cada cambio |
| `input.SetSubmitted(f)` | llama a `f(campo, texto)` con Enter |

Esc quita el foco. En el móvil, en la app o en el navegador, tocar el campo abre el
teclado.

## stage

Ejecuta otro script dentro de un rectángulo. Mira
[Escenarios](animacao.md#escenarios-uiaddstage).

| Uso | Significado |
|---|---|
| `stage.code` | el script; asignarlo lo empieza de nuevo |
| `stage.paused` | congela |
| `stage.running` | si se está ejecutando (solo lectura) |
| `stage.error` | el último mensaje de error, o `""` (solo lectura) |
| `stage.focused` | si tiene el teclado; se puede asignar |
| `stage.Restart()` | empieza de cero |
