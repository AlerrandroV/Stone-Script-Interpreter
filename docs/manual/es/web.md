# Navegador

<!-- arte: web 7 -->

El intérprete también se compila a WebAssembly. Con él, el build genera **una sola
página HTML** con el juego dentro:

```sh
mindstone build juego.ss --name "Mi Juego" --runtime mindstone-web.html
```

`juego.html` se abre con doble clic, sin servidor, y se puede alojar en GitHub
Pages, en itch.io (tipo "HTML") o en cualquier sitio.

[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) está en [Instalación](instalacao.md#descargar). Abierto sin
un juego, pide scripts `.ss` de tu disco y los ejecuta.

## Diferencias

| Asunto | En el navegador |
|---|---|
| Pantalla | un `<canvas>` con la misma fuente que la ventana |
| Esc | llega al script, no cierra el juego |
| [storage](dados.md) | se guarda en IndexedDB; desaparece si el usuario borra los datos del sitio |
| [sonido](som.md) | empieza después del primer clic, toque o tecla |
| `loc.Leave()` | muestra "Fim de jogo" (fin del juego) y un botón para empezar de nuevo |
| [red](rede.md) | solo con sitios que permiten el acceso de otras páginas |
| `sys.os` | `"Web"` |
| teclado del móvil | se abre al tocar un [campo de texto](interface.md#listas-pestañas-y-campos) |

## Un sitio entero en StoneScript

Este manual lo es. Las piezas:

- [`config.fit`](configuracao.md#llenar-la-pantalla) ajusta la cuadrícula a la
  página;
- [`web.path`](configuracao.md#web) da una dirección a cada pantalla y hace que
  funcione el botón Atrás;
- [`web.language`](configuracao.md#web) dice en qué idioma abrir;
- [`web.Open` y `web.Copy`](configuracao.md#web) abren enlaces y copian texto;
- [`ui`](interface.md) hace menús, búsqueda y desplazamiento;
- el paquete [`markdown`](markdown.md) muestra los textos.

> [!NOTE]
> Los lectores de pantalla y los buscadores no leen lo que hay en un canvas. Por
> eso este manual también existe en
> [Markdown en GitHub](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## iPhone y iPad

Aloja la página en `https`, ábrela en Safari y usa Compartir → **Añadir a pantalla
de inicio**. El juego recibe un icono y se abre a pantalla completa.

## Generar el runtime

Con [Emscripten](https://emscripten.org) instalado:

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Sale `build-web/mindstone-web.html`.
