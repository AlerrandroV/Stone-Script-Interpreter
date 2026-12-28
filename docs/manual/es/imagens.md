# Imágenes

<!-- arte: imagem 7 -->

MindStone convierte una imagen en código que la dibuja con caracteres. Cada
carácter muestra un bloque de 2×4 puntos en dos colores, el de los puntos y el
del fondo, elegidos para dar el menor error. La conversión se hace una vez,
antes: el juego solo dibuja el resultado.

## Convertir

En el ordenador, con un PNG:

```sh
mindstone image heroe.png              # crea heroe.ss
mindstone image foto.png --width 60    # con 60 caracteres de ancho
```

Sin `--width`, cada píxel es un punto: un dibujo de 32×32 ocupa 16×8 caracteres.
Las demás opciones están en
[Línea de comandos](linha-de-comando.md#mindstone-image).

En el móvil, toca ☰ e **Importar arquivo** (importar archivo), en el
[proyecto](ide-android.md), y elige la imagen. La app acepta también JPG, WebP y
lo que Android pueda abrir, pregunta el nombre y el ancho y muestra una vista
previa.

## Dibujar

El archivo creado se usa como cualquier otro [módulo](arquivos.md):

```stonescript trecho
var heroe = import heroe
heroe.Draw(10, 5)
```

| En el módulo | Qué es |
|---|---|
| `Draw(x, y)` | dibuja la imagen con la esquina superior izquierda en `x`, `y` |
| `Draw(x, y, cuadro)` | dibuja uno de los cuadros |
| `w`, `h` | ancho y alto en caracteres |
| `frames` | el número de cuadros |

La imagen está en la misma capa que `draw.Bg`: detrás de los componentes y de
los prints (mira [Orden de las capas](desenho.md#orden-de-las-capas)). Lo que pasa del borde
de la pantalla se corta.

## Animar

Da varias imágenes del mismo tamaño, una para cada cuadro:

```sh
mindstone image andar1.png andar2.png andar3.png    # crea andar.ss
```

En el móvil, elígelas todas a la vez: el orden es el de los números de los
nombres. `Draw` vuelve al primer cuadro después del último, así que basta un
número que crece:

```stonescript rodar 40x6
var babosa = image.New(ascii
8 3 2
#5ac85a#141e28#287846#c8faaa
⠀⣠⣴⣶⣶⣦⣄⠀
.AAAAAA.
........
⣸⠛⢰⠀⡆⠀⠀⣇
ADB.B..A
.AAAAAA.
⢿⠀⠀⠒⠀⠀⣀⡿
A..B..AA
.AAAAAC.
⠀⠀⠀⠀⠀⠀⠀⠀
........
........
⣠⣶⢠⠀⡄⠀⣶⣤
ADB.B.AA
..AAAA..
=
asciiend)
draw.Bg(0, 0, #23304a, 40, 6)
babosa.Draw((time / 3) % 48 - 8, 2, time / 12)
```

Las filas iguales a las del cuadro anterior no se escriben de nuevo.

## Dibujos más nítidos

- Cada bloque de 2×4 puntos tiene solo dos colores. Un dibujo con hasta dos por
  bloque sale exactamente igual; con más, los parecidos se juntan.
- Son hasta 63 colores en toda la imagen. `--colors` usa menos, y el archivo es
  más pequeño.
- Los puntos transparentes dejan ver lo que hay detrás. Un bloque con algún
  punto transparente tiene un solo color, el que mejor le va.
- Una foto de 60×20 caracteres ocupa unos 7 KB de código, y unos 4 KB en el
  juego generado para Android.

## El texto de la imagen

El módulo guarda la imagen en un texto y la crea con `image.New`, que también se
puede usar directamente, como en el ejemplo de arriba.

| Función | Hace |
|---|---|
| `image.New(texto)` | crea una imagen, con `Draw`, `w`, `h` y `frames` |

El texto empieza por el ancho, el alto y el número de cuadros. La segunda línea
tiene los colores: el primero es `A`, luego `B`, y así hasta `Z`, de `a` a `z`,
de `0` a `9` y `*`. Después, cada fila de la imagen son tres líneas: los puntos,
en caracteres braille, el color de los puntos y el del fondo. `.` es
transparente, y `=` repite la fila del cuadro anterior.

El máximo es de 500×500 caracteres por cuadro. Un texto con un error detiene el
script y muestra su línea.

## Dónde aparece

| Dónde | Los puntos |
|---|---|
| Ventana, navegador y Android | cuadrados, sin espacio entre ellos |
| Terminal | los de la fuente de la terminal, normalmente redondos |

Los caracteres braille escritos en un texto siguen redondos en todas partes.
