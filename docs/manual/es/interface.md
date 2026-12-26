# Componentes de interfaz

<!-- arte: interface 7 -->

`ui` monta pantallas con componentes: paneles, botones, listas, campos de texto.
Sigue el `ui` de Stone Story y añade lo que faltaba para programas más grandes,
como el desplazamiento y las tablas. Funciona en la terminal, en la ventana, en
Android y en el navegador.

## El primer botón

```stonescript rodar 40x8
var clics = 0
var letrero

func AlPulsar(b)
  clics++
  letrero.text = "Clics: " + clics

?loc.begin
  letrero = ui.AddText("Haz clic en el botón")
  letrero.h = 1
  letrero.y = -2
  var b = ui.AddButton()
  b.text = "Clic"
  b.h = 3
  b.y = 1
  b.SetPressed(AlPulsar)
```

Tres diferencias con las [impresiones](desenho.md):

- los componentes se crean **una vez**, en `?loc.begin`, y se quedan en la
  pantalla;
- para cambiar algo, cambia la propiedad: `letrero.text = "…"`;
- una [función](funcoes.md#funciones-como-valores) avisa del clic.

`ui.Clear()` lo borra todo, y `c.Recycle()` borra un componente.

## Posición

`dock` elige un punto del padre, `anchor` elige un punto del propio componente, y
los dos se juntan. Casi siempre tienen el mismo valor. `x` e `y` lo desplazan
desde ahí.

```stonescript rodar 40x9
?loc.begin
  for lugar : [top_left, top_right, center_center, bottom_left, bottom_right]
    var t = null
    t = ui.AddText(lugar)
    t.h = 1
    t.anchor = lugar
    t.dock = lugar
```

Los nueve puntos son `top_left`, `top_center`, `top_right`, `center_left`,
`center_center` (el predeterminado), `center_right`, `bottom_left`,
`bottom_center` y `bottom_right`.

## Paneles

Un panel agrupa componentes. Mueve el panel, y todo va con él:

```stonescript rodar 40x9
var panel
?loc.begin
  panel = ui.AddPanel()
  panel.w = 24
  panel.h = 6
  panel.style = 3
  panel.color = #7fd7ff
  var t = ui.AddText("Dentro del panel")
  t.Fit()
  panel.Add(t)
panel.x = math.RoundToInt(math.Sin(time * 0.05) * 7)
```

Un texto nace con 5 líneas de alto, como en el juego original. `t.Fit()` lo deja
con el alto de lo que tiene escrito, lo que ayuda a centrarlo.

`clip = true` corta lo que se sale del panel, y `bg` pinta el fondo.

## Texto con colores y enlaces

```stonescript rodar 40x5
var aviso = ""
func Abrir(t, destino)
  aviso = "clic en " + destino
?loc.begin
  var t = ui.AddText("Algo de [color=#ffd75f]oro[/color] y un [link=inicio][color=#7fd7ff]enlace[/color][/link]")
  t.SetLinked(Abrir)
>`0,4,#gray,@aviso@
```

| Marca | Efecto |
|---|---|
| `[color=#color]…[/color]` | color de las letras |
| `[bg=#color]…[/bg]` | color del fondo |
| `[link=destino]…[/link]` | se puede pulsar; llama a la función dada a `SetLinked` |
| `[raw=N]` | muestra los N caracteres siguientes tal como están |

## Listas, pestañas y campos

```stonescript rodar 40x11
var lista
var nombres = [manzana, banana, uva, naranja, lima, mango, higo]

func Filtrar(campo, texto)
  var hallados = []
  for n : nombres
    ?string.IndexOf(n, texto) >= 0
      hallados.Add(n)
  lista.items = hallados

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
  lista.items = nombres
```

Haz clic en el campo para escribir. `ui.typing` dice si algún campo tiene el
teclado, para que el juego no reaccione a las letras escritas. En el móvil, tocar
el campo abre el teclado de la pantalla.

## Tablas

```stonescript rodar 40x8
?loc.begin
  var t = ui.AddTable()
  t.rows = [["Nombre", "Puntos"], ["Ana", 120], ["Beto", 95]]
```

La primera fila es la cabecera. Para cambiar los datos, asigna `rows` otra vez.

## Desplazamiento

`ui.AddScroll()` es un panel que se desplaza con la rueda del ratón, con el dedo o
con la barra. El contenido puede ser más alto que él:

```stonescript rodar 40x8
?loc.begin
  var r = ui.AddScroll()
  r.w = 30
  r.h = 7
  var y = 0
  for i = 1..20
    var t = null
    t = ui.AddText("Línea " + i)
    t.anchor = top_left
    t.dock = top_left
    t.y = y
    r.Add(t)
    y++
```

## Todos los componentes

Cada propiedad y función está en la [referencia de ui](referencia-ui.md). Las
animaciones y otros scripts dentro de la pantalla están en
[Animación y escenarios](animacao.md).
