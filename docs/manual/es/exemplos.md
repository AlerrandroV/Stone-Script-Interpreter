# Juegos de ejemplo

Los juegos de abajo vienen en la carpeta `examples/` del proyecto. Aquí se
ejecutan dentro de la página: haz clic en el juego para jugar, y pulsa Esc para
devolver el teclado a la página. Los juegos están en portugués.

## Snake

Las flechas, WASD o el toque giran; Enter vuelve a empezar. El récord se guarda
con [storage](dados.md).

<!-- jogo: snake 40x20 -->

[Código de Snake](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/snake.ss)

## Cripta

Un juego de disparos en primera persona con tres niveles, monstruos y texturas,
escrito entero en StoneScript. Necesita 120 columnas, así que ejecútalo en el
ordenador o en la app de Android:

```sh
mindstone --window examples/cripta.ss
```

| Acción | Teclado | Mando |
|---|---|---|
| Andar | WASD o ↑ ↓ | palanca izquierda |
| Girar | ← → | palanca derecha |
| Disparar | Espacio | R2 |
| Correr | Shift | L1 |
| Mapa | Tab | Select/Share |
| Pausa | P | Start/Options |
| Sonido | M | |

En la pantalla táctil, arrastra en el lado izquierdo para andar y en el derecho
para apuntar. Mantén pulsado ATIRAR (disparar) para seguir disparando, y arrastra
sin soltar para corregir la puntería: gira a la mitad de la velocidad, con más
precisión. Los botones aparecen con el primer toque.

[Código de Cripta](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/cripta.ss)

## Freedoom

El primer nivel de [Freedoom](https://freedoom.github.io) para recorrerlo por
dentro: el mapa de verdad, con alturas, escaleras, puertas, ascensores, texturas
y luz. Cada letra es un cuadrado de color lleno, como en la Cripta, y los monstruos,
objetos y armas están dibujados con letras, en `figuras.ss`. Sobre las paredes, el
suelo y el techo van signos al azar, en un tono distinto del fondo: braille, letras o
ninguno. El motor está escrito entero en
StoneScript. Encuentra la llave azul y la salida, con cuatro tipos de monstruo,
cuatro armas, objetos y barriles que explotan. Pide 120 columnas y 36 filas:

```sh
mindstone --window examples/freedoom/main.ss
```

| Acción | Teclado | Táctil | Mando |
|---|---|---|---|
| Andar | WASD o ↑ ↓ | arrastra a la izquierda | palanca izquierda |
| Girar | ← → o Q, E | arrastra a la derecha | palanca derecha |
| Abrir, llamar al ascensor | Espacio | ABRIR | A |
| Correr | Shift | | L1 |
| Disparar | F o Ctrl | mantén ATIRAR (disparar) y arrastra para apuntar | R2 |
| Cambiar de arma | 1 a 4, o Tab | ARMA | Y |
| Cambiar el fondo | V | FUNDO (fondo) | X |

El mapa y el color de las paredes vienen del archivo de Freedoom, mediante el conversor
`tools/freedoom.py`, y siguen su licencia, que está en la carpeta del juego.

[Código de Freedoom](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/freedoom/main.ss)

## Bloques

Encaja las piezas que caen y completa líneas. Todo en la pantalla se dibuja con
puntos [braille](imagens.md): cada bloque tiene 8x8 puntos, la pieza se desliza
punto a punto y la línea completa se convierte en polvo. Pide 84 columnas y 42
filas en el ordenador; en el móvil, se juega en vertical.

```sh
mindstone --window examples/blocos.ss
```

| Acción | Teclado | Táctil | Mando |
|---|---|---|---|
| Mover | ← → | arrastra hacia los lados | cruceta |
| Bajar | ↓ | arrastra hacia abajo | ↓ |
| Girar | ↑, Z al revés | un toque | A, B al revés |
| Soltar | Espacio | desliza rápido hacia abajo | ↑ |
| Guardar la pieza | C | toca GUARDA (guardar) | L1 |
| Pausa | P | toca PONTOS (puntos) | Start/Options |
| Música | M | en la pausa, abajo | Select/Share |

El contorno punteado muestra dónde caerá la pieza. Cada diez líneas sube el nivel
y las piezas caen más deprisa. El propio script crea las imágenes, con
[`image.New`](imagens.md#el-texto-de-la-imagen).

[Código de los bloques](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/blocos.ss)

## Isla

Un mapa sin fin hecho con [ruido](matematica.md#ruido-terrenos-y-nubes). Las
flechas, WASD o arrastrar mueven el mapa, y Enter va a otro mundo.

<!-- jogo: ilha 64x24 -->

[Código de Isla](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/ilha.ss)

## Sonidos

Un tablero de efectos y una melodía en los seis [timbres](som.md#timbres). Dentro
de la página no sonaría, así que ejecútalo en el ordenador o en la app:

```sh
mindstone examples/sons.ss
```

[Código de Sonidos](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/sons.ss)

## Piano

Un teclado de dos octavas para escribir la música de tus juegos. En el móvil,
toca con varios dedos o deslízalos por las teclas.

```sh
mindstone --window examples/piano.ss
```

1. **GRAVAR** (grabar) empieza la grabación, que cuenta desde la primera nota.
   Otra vez, para. El límite es un minuto.
2. Una ventana pregunta el nombre de la música. **OUVIR** (escuchar) reproduce lo
   grabado, **DESCARTAR** lo tira y **SALVAR** (guardar) lo guarda en un archivo
   WAV.
3. **MÚSICAS** abre todas las que guardaste, para escuchar, renombrar, copiar el
   código, exportar o borrar.

### Llevar la música a tu juego

| | WAV | Código |
|---|---|---|
| Qué es | el sonido exacto de lo que tocaste | un `audio.Notes([…])` |
| Cómo sale | **EXPORTAR** abre la pantalla de guardar del sistema; en el navegador, descarga el archivo | **CÓDIGO** lo copia; pégalo en tu script |
| En el juego | pon el archivo en el proyecto y usa `audio.Load("tema.wav")` | nada más |
| Tamaño | unos 5 MB por minuto | pocas líneas |

En la app de Android, abre el proyecto del juego y trae el archivo con
**Importar**, en el menú ☰. El código queda así:

```stonescript
// Hecho con el Piano de mindstone
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

### Teclas

| Acción | Teclado |
|---|---|
| Octava de abajo | Z S X D C V G B H N J M |
| Octava de arriba | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Grabar, escuchar | Espacio, Enter |
| Músicas, copiar el código | L, P |
| Cambiar la octava | ← → |
| Cambiar el timbre, el ritmo | ↑, ↓ |

El **ritmo** es la precisión del código: con 0,05 s sigue mejor lo que tocaste, y
con 0,25 s queda más corto. Puedes cambiarlo después de grabar, y no cambia el
WAV. El código guarda una sola melodía: cuando empieza una nota, las anteriores
paran, salvo si empiezan juntas, como un acorde.

[Código de Piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

## Novedades

Muestra las últimas versiones de MindStone, pedidas a GitHub con [http](rede.md) y
leídas con [JSON](json.md). Toca o pulsa Enter para actualizar. Necesita internet,
así que ejecútalo en tu ordenador, en la app de Android o en una página generada:

```sh
mindstone --window examples/noticias.ss
```

[Código de las novedades](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/noticias.ss)

## Hola

El ejemplo más pequeño: texto, colores y una tecla.

<!-- jogo: hello 50x12 -->

## El propio manual

El sitio de este manual también es un ejemplo: el menú, la búsqueda, las páginas
y las animaciones son scripts de la carpeta
[site/](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/site).
Para ejecutarlo en la terminal, desde el código del proyecto:

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone -I ../docs -I ../examples main.ss
```
