# El paquete markdown

Un lector de Markdown escrito en StoneScript. Lee el texto y monta la página con
componentes de [ui](interface.md). Es lo que muestra este manual.

```sh
mindstone pkg install markdown
```

```stonescript trecho
config.fit = true
var md = import markdown
var area

func Abrir(texto, destino)
  web.Open(destino)

?loc.begin
  md.AoClicar(Abrir)
  area = ui.AddScroll()
  area.w = screen.w
  area.h = screen.h
  md.Montar(area, md.Ler(file.Read("guia.md")), screen.w - 2)
```

## Qué entiende

- títulos, párrafos, líneas `---` y comentarios `<!-- -->`;
- **negrita**, *cursiva*, `código` y [enlaces](markdown.md);
- listas con y sin números, con niveles;
- citas y avisos como `> [!NOTE]`;
- tablas;
- bloques de código, con colores para `stonescript`, `lua` y `sh`.

No entiende HTML, imágenes (se convierten en enlaces) ni tablas dentro de listas.

## Funciones

Los nombres están en portugués:

| Función | Hace |
|---|---|
| `Ler(texto)` | leer: devuelve la lista de bloques |
| `Montar(panel, bloques, ancho)` | montar: crea los componentes y devuelve el alto |
| `Titulos()` | `[ancla, y, nivel, texto]` de cada título de la última página |
| `Posicao(ancla)` | la línea de un título, o `-1` |
| `Linha(texto)` | una línea de Markdown como texto con marcas de `ui` |
| `Codigo(texto, lenguaje)` | código con colores |
| `Ancora(titulo)` | el ancla, igual que la de GitHub |
| `SemMarcas(texto)` | el texto sin el formato |
| `Simples(texto)` | en minúsculas y sin acentos, para búsquedas |

## Ganchos

| Función | Cuándo llama |
|---|---|
| `AoClicar(f)` | `f(texto, destino)`, al pulsar un enlace |
| `AoComentar(f)` | `f(panel, comentario, y, ancho)`, para cada `<!-- … -->` |
| `AoCodigo(f)` | `f(panel, bloque, y, ancho)`, después de cada bloque de código |

Los dos últimos devuelven el alto que usaron. Con ellos el manual cambia
`<!-- arte: capa 17 -->` por una animación y pone un escenario debajo de los
ejemplos marcados con `rodar`. En GitHub, los comentarios no aparecen.

## Colores

Cámbialos antes de montar: `md.cor_link = #ff8800`. Los demás son `cor_texto`,
`cor_titulo`, `cor_subtitulo`, `cor_forte`, `cor_enfase`, `cor_codigo`,
`cor_apagada`, `cor_borda`, `fundo_codigo`, `cor_palavra`, `cor_funcao`,
`cor_string`, `cor_numero` y `cor_comentario`.

## Otros idiomas

Las anclas y las búsquedas funcionan con las letras del portugués, del español y
del ruso. Los títulos de los avisos vienen en portugués; para cambiarlos, asigna
los cuatro:

```stonescript trecho
var md = import markdown
md.avisos = ["TIP", "WARNING", "IMPORTANT", "NOTE"]
```
