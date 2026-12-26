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
2. **OUVIR** (escuchar) reproduce lo grabado.
3. **COPIAR** pone el código de la música en el portapapeles. Pégalo en tu
   script:

```stonescript
// Hecho con el Piano de mindstone
var musica = audio.Notes(["C4", "-", 0, ["E4", "G4"]], 0.2, "chip")
?loc.begin
  musica.Play()
```

| Acción | Teclado |
|---|---|
| Octava de abajo | Z S X D C V G B H N J M |
| Octava de arriba | Q 2 W 3 E R 5 T 6 Y 7 U I |
| Grabar, escuchar | Espacio, Enter |
| Copiar, borrar | P, L |
| Cambiar la octava | ← → |
| Cambiar el timbre, el ritmo | ↑, ↓ |

El **ritmo** es la precisión de la grabación: con 0,05 s sigue mejor lo que
tocaste, y con 0,25 s el código queda más corto. Puedes cambiarlo, igual que el
timbre, después de grabar. El código guarda una sola melodía: cuando empieza una
nota, las anteriores paran, salvo si empiezan juntas, como un acorde.

[Código de Piano](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/examples/piano.ss)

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
