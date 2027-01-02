# Arquitectura

<!-- arte: arquitetura 7 -->

El proyecto es una biblioteca de C++17, `stone_core`, con un programa pequeño para
cada lugar donde se ejecuta.

## Del texto a la pantalla

| Etapa | Archivo | Hace |
|---|---|---|
| Líneas lógicas | `src/source.cpp` | une los `^`, quita comentarios, separa bloques `ascii` |
| Lexer | `src/lexer.cpp` | convierte cada línea en tokens |
| Parser | `src/parser.cpp` | monta el árbol (`include/stone/ast.hpp`) |
| Compilador | `src/compiler.cpp` | convierte el árbol en bytecode (`include/stone/bytecode.hpp`) |
| Máquina virtual | `src/vm.cpp` | ejecuta el bytecode en cada frame |
| Intérprete | `src/interpreter.cpp` | módulos, nombres globales, conversiones y comparaciones |
| Runtime | `src/runtime.cpp` | pantalla, entrada y `config`; ejecuta los frames |

Cada script y cada función se compilan una vez, en la memoria, la primera vez
que se ejecutan. Los parámetros y las variables de función y de bucle se
convierten en registros numerados, y las variables del script, en posiciones de
la instancia: ninguna se busca por su nombre mientras el juego corre. Un paquete lleva
el texto de los scripts, no el bytecode, que puede cambiar de una versión a otra.

## Bibliotecas nativas

| Archivo | Contenido |
|---|---|
| `src/natives.cpp` | `math`, `string`, `color`, `storage` |
| `src/runtime.cpp` | `draw`, `config`, `mouse`, `keyboard`, `touch`, `web`… |
| `src/ui.cpp` | `ui` |
| `src/advanced_math.cpp` | las [matemáticas](matematica.md) avanzadas |
| `src/audio_library.cpp` | el objeto `audio`, con `src/synth.cpp` (ondas y timbres) y `src/audio.cpp` (WAV y mezclador) |
| `src/image.cpp` | el objeto `image`. Quien convierte las [imágenes](imagens.md) es `src/image_convert.cpp`, que no va en los juegos |
| `src/file_library.cpp` | el objeto [`file`](ferramentas.md): la carpeta del programa, de la que un script no sale |
| `src/http_library.cpp` | el objeto [`http`](rede.md) y la cola de pedidos (`src/http.cpp`). Quien habla con la red es cada sistema: `src/http_curl.cpp` en las computadoras, `web/shell.html` en el navegador y `GameNetwork.kt` en Android |
| `src/json_library.cpp` | los objetos de [JSON](json.md) |
| `src/lua_bridge.cpp` | el puente con Lua |

Un objeto nativo es un `HostObject`: un mapa de propiedades y otro de funciones.
La prueba del manual lee esos mapas para saber qué hay que documentar.

## Dónde se ejecuta

| Programa | Archivos |
|---|---|
| Terminal | `src/terminal_runner.cpp`, `src/terminal_posix.cpp`, `src/terminal_windows.cpp` |
| Ventana | `src/window_runner.cpp` (SDL3) |
| Navegador | `src/web_runner.cpp` y `web/shell.html` |
| Android, la pantalla del juego | `android/player/` (Kotlin, con el núcleo por JNI) |
| Android, los juegos generados | `android/game/`: solo la pantalla del juego |
| Android, el IDE | `android/app/`: proyectos, editor, versiones, GitHub y terminal |
| Android, la pantalla de la terminal | `android/terminal/`: compila las bibliotecas de terminal de Termux |

Cada uno entrega la entrada al `Runtime`, pide un frame y muestra la cuadrícula
que resulta. La ventana y el navegador dibujan con la misma fuente de mapa de
bits, un recorte de GNU Unifont.

El `Mixer` suma los sonidos, y cada programa lleva el resultado a la salida: SDL3
en el ordenador, `AudioTrack` en Android y Web Audio en el navegador.

## La ui

`Ui` es un árbol de nodos. En cada frame:

1. la entrada va al componente bajo el puntero, y se llaman las funciones que dio
   el script;
2. los escenarios visibles avanzan un frame;
3. el script se ejecuta y puede cambiar los componentes;
4. el árbol se dibuja encima de `draw` y debajo de las impresiones.

Un escenario es un `Runtime` completo dentro de otro, con su storage en memoria.

## Empaquetado

`src/bundle.cpp` junta los scripts en un paquete y lo añade al runtime.
`src/apk.cpp` monta y firma el APK, y `src/packages.cpp` se ocupa de
`mindstone pkg`.

## Decisiones

La
[especificación](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md)
(en portugués) dice, regla por regla, qué viene del manual del juego y qué es una
decisión de este proyecto. En caso de duda sobre el lenguaje, es la referencia.
