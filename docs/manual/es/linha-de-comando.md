# Línea de comandos

## Ejecutar

```sh
mindstone                 # abre la consola
mindstone juego.ss        # se ejecuta en la terminal
mindstone --window juego.ss
mindstone juego.ss nivel3 # con un argumento, en sys.args
mindstone --text suma.ss 1 2
```

| Opción | Hace |
|---|---|
| `--window` | abre en una ventana |
| `--check` | solo comprueba la sintaxis |
| `--width N`, `--height N` | tamaño inicial de la pantalla |
| `--fps N` | frames por segundo iniciales |
| `--seed N` | fija los números al azar |
| `-I CARPETA` | otra carpeta donde buscar los archivos importados |
| `--storage CARPETA` | dónde se guarda el storage |
| `--no-storage` | storage solo en memoria |
| `--text` | se ejecuta una vez, [sin pantalla](ferramentas.md#programas-sin-pantalla) |
| `--files CARPETA` | la [carpeta](ferramentas.md#la-carpeta-del-programa) en la que el script lee y escribe archivos |
| `--` | lo que viene después es del script, aunque empiece con `-` |
| `--version`, `--help` | versión y ayuda |

## Probar sin pantalla

| Opción | Hace |
|---|---|
| `--frames N` | ejecuta N frames e imprime la pantalla final como texto |
| `--press F:ACCIÓN` | pulsa una [acción](teclado.md#acciones-key) en el frame F |
| `--audio ARCHIVO.wav` | con `--frames`, escribe el [sonido](som.md) que tocaría el juego |
| `--screenshot ARCHIVO.bmp` | con `--window` y `--frames`, guarda el último frame |
| `--ast`, `--tokens` | muestran cómo se leyó el script |

```sh
mindstone --seed 1 --frames 40 --press 10:down examples/snake.ss
```

Si hay un error de ejecución, el código de salida es 1. Sirve para pruebas
automáticas.

## mindstone build

Genera un ejecutable con el juego dentro. Mira
[Generar un ejecutable](distribuir.md).

| Opción | Hace |
|---|---|
| `-o ARCHIVO` | dónde guardarlo |
| `--name NOMBRE` | nombre del juego y de su carpeta de storage |
| `--runtime ARCHIVO` | el `mindstone` de otro sistema |
| `--terminal` | el juego se abre en la terminal, no en una ventana |
| `--text` | un programa [sin pantalla](ferramentas.md#programas-sin-pantalla), que se ejecuta una vez |
| `--app` | genera un `.app` de macOS |
| `-I CARPETA` | otra carpeta donde buscar los archivos importados |
| `--add RUTA` | lleva un archivo o una carpeta más para [`file.Read`](distribuir.md#archivos-de-texto) |
| `--icon ARCHIVO` | Android: icono, un PNG cuadrado (432x432, por ejemplo) |
| `--key ARCHIVO` | Android: clave de firma (PEM) |
| `--package NOMBRE` | Android: identificador de la app |
| `--version-code N` | Android: número de la versión |
| `--version-name TEXTO` | Android: versión que ve el usuario |

## mindstone image

Convierte un PNG en un script que lo dibuja. Mira [Imágenes](imagens.md).

```sh
mindstone image heroe.png
mindstone image andar1.png andar2.png -o andar.ss --width 12
```

| Opción | Hace |
|---|---|
| `-o ARCHIVO` | dónde guardar; sin ella, el nombre de la imagen con `.ss` |
| `--width N` | ancho en caracteres, hasta 500; sin ella, un punto para cada píxel |
| `--colors N` | número de colores, de 2 a 63 |

## mindstone pkg

Instala [paquetes](pacotes.md).

| Comando | Hace |
|---|---|
| `search [TÉRMINO]` | busca en el índice |
| `info NOMBRE` | versiones y dependencias |
| `install [NOMBRE[@VERSIÓN]…]` | instala; sin nombres, lo que está en `packages.cfg` |
| `update [NOMBRE…]` | actualiza |
| `remove NOMBRE…` | borra |
| `list` | muestra los instalados |

`-g` usa la carpeta global, y `--index URL` usa otro índice.

## Juegos generados

Un ejecutable generado acepta `--frames`, `--press`, `--seed`, `--width`,
`--height`, `--fps`, `--storage`, `--no-storage`, `--window`, `--terminal`,
`--screenshot`, `--audio`, `--text` y `--files`. Las otras palabras, y lo que viene
después de `--`, son los [argumentos](ferramentas.md#argumentos) del juego.
