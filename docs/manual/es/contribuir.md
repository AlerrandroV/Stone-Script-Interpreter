# Contribuir

<!-- arte: contribuir 7 -->

Los informes de errores, las correcciones del manual, los paquetes y el código son
bienvenidos en
[github.com/AlerrandroV/Stone-Script-Interpreter](https://github.com/AlerrandroV/Stone-Script-Interpreter).

## Preparar el entorno

En Linux, instala antes las cabeceras de la ventana:

```sh
sudo apt install cmake g++ libreadline-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
  wayland-protocols libegl1-mesa-dev libgles2-mesa-dev libdrm-dev \
  libgbm-dev libudev-dev libdbus-1-dev libdecor-0-dev
```

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Sin la ventana, `-DMINDSTONE_WINDOW=OFF` evita las cabeceras.

## Pruebas

Cada `tests/test_*.cpp` es un programa sencillo con `CHECK` y `CHECK_EQ`. El CI
las ejecuta todas en Linux, macOS y Windows, con sanitizers y en otras
arquitecturas.

Un error corregido lleva una prueba que fallaba antes de la corrección.

Antes de enviar un cambio, ejecuta `tools/check.sh`: compila, ejecuta las pruebas,
busca defectos en el C++ con `clang-tidy` 18 y, si hay un Android SDK, revisa la
app. Para una sola parte, usa `tools/check.sh core`, `tidy` o `android`.

## El manual cambia junto con el código

Las páginas están en `docs/manual/`. Todo cambio en el código que altere lo que ve
el usuario actualiza el manual **en el mismo commit**. La prueba `docs` ayuda, y
falla cuando:

- una función nativa, un componente o una opción no está en el manual;
- un enlace o un ancla no existe;
- un ejemplo no compila, o uno marcado con `rodar` da error;
- una página no está en el sumario (`docs/manual/README.md`);
- una traducción no tiene las mismas páginas, o una página no tiene los mismos
  títulos, ejemplos, tablas y enlaces.

Las pruebas `site_*` abren todas las páginas en el sitio, en todos los idiomas, en
pantalla ancha y de móvil, y ejecutan las animaciones.

### Escribir una página

Es Markdown común, que también se lee en GitHub. El sitio entiende tres cosas más:

| En el archivo | En el sitio |
|---|---|
| ` ```stonescript rodar 40x8 ` | el ejemplo se ejecuta justo debajo, en 40 columnas por 8 líneas |
| `<!-- arte: nombre 7 -->` | la animación `site/arte/nombre.ss`, con 7 líneas |
| `<!-- jogo: snake 40x20 -->` | el juego `examples/snake.ss` |

Un trozo de código que no se ejecuta solo, porque importa un archivo que el lector
no tiene, usa ` ```stonescript trecho `. Su sintaxis se comprueba igual.

### Traducciones

El manual se escribe en portugués, en `docs/manual/`, y se traduce en las carpetas
`en`, `es` y `ru`, con los mismos nombres de archivo. Un cambio en una página se
hace en las cuatro. Los textos del propio sitio, y las palabras dentro de las
animaciones, están en `site/textos.ss`.

El código de los ejemplos también se traduce, menos lo que se escribe tal cual:
`rodar`, `trecho` y los nombres de funciones y archivos.

### Ver el sitio

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone --window -I ../docs -I ../examples main.ss
```

El sitio se publica solo con cada push a `main`.

## Publicar una versión

Cambia el número en `project(mindstone VERSION …)`, en `CMakeLists.txt`, y en los
dos archivos que menciona. Cuando el cambio llega a `main` y pasan todas las
pruebas, el workflow `release.yml` crea solo la etiqueta y la
[Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases), con los
binarios, el APK firmado y la página web.

Para comprobarlo antes, sin publicar nada:

```sh
GH_REPO=AlerrandroV/Stone-Script-Interpreter tools/release.sh COMMIT --dry-run
```
