# Architecture

<!-- arte: arquitetura 7 -->

The project is a C++17 library, `stone_core`, with a thin program for each place
where it runs.

## From text to screen

| Stage | File | Does |
|---|---|---|
| Logical lines | `src/source.cpp` | joins `^`, removes comments, sets `ascii` blocks apart |
| Lexer | `src/lexer.cpp` | turns each line into tokens |
| Parser | `src/parser.cpp` | builds the tree (`include/stone/ast.hpp`) |
| Compiler | `src/compiler.cpp` | turns the tree into bytecode (`include/stone/bytecode.hpp`) |
| Virtual machine | `src/vm.cpp` | runs the bytecode every frame |
| Interpreter | `src/interpreter.cpp` | modules, global names, conversions and comparisons |
| Runtime | `src/runtime.cpp` | screen, input and `config`; runs the frames |

Each script and each function is compiled once, in memory, the first time it
runs. Parameters, function variables and loop variables become numbered
registers, and script variables become positions of the instance: none is
looked up by name while the game runs. A package carries the text of the scripts, not
the bytecode, which may change from one version to the next.

## Native libraries

| File | Contents |
|---|---|
| `src/natives.cpp` | `math`, `string`, `color`, `storage` |
| `src/runtime.cpp` | `draw`, `config`, `mouse`, `keyboard`, `touch`, `web`… |
| `src/ui.cpp` | `ui` |
| `src/advanced_math.cpp` | the advanced [math](matematica.md) |
| `src/audio_library.cpp` | the `audio` object, with `src/synth.cpp` (waves and timbres) and `src/audio.cpp` (WAV and mixer) |
| `src/image.cpp` | the `image` object. [Images](imagens.md) are converted by `src/image_convert.cpp`, which does not go into games |
| `src/file_library.cpp` | the [`file`](ferramentas.md) object: the program's folder, which a script does not leave |
| `src/http_library.cpp` | the [`http`](rede.md) object and the queue of requests (`src/http.cpp`). Each system does the talking: `src/http_curl.cpp` on computers, `web/shell.html` in the browser and `GameNetwork.kt` on Android |
| `src/json_library.cpp` | the [JSON](json.md) objects |
| `src/lua_bridge.cpp` | the bridge to Lua |

A native object is a `HostObject`: a map of properties and another of functions.
The manual's test reads these maps to know what has to be documented.

## Where it runs

| Program | Files |
|---|---|
| Terminal | `src/terminal_runner.cpp`, `src/terminal_posix.cpp`, `src/terminal_windows.cpp` |
| Window | `src/window_runner.cpp` (SDL3) |
| Browser | `src/web_runner.cpp` and `web/shell.html` |
| Android, the game's screen | `android/player/` (Kotlin, with the core through JNI) |
| Android, the games built | `android/game/`: only the game's screen |
| Android, the IDE | `android/app/`: projects, editor, versions, GitHub and terminal |
| Android, the terminal's screen | `android/terminal/`: compiles Termux's terminal libraries |

Each one hands the input to the `Runtime`, asks for a frame and shows the
resulting grid. The window and the browser draw with the same bitmap font, a
subset of GNU Unifont.

The `Mixer` adds the sounds up, and each program takes the result to the output:
SDL3 on a computer, `AudioTrack` on Android and Web Audio in the browser.

## The ui

`Ui` is a tree of nodes. In each frame:

1. the input goes to the component under the pointer, and the functions given by
   the script are called;
2. the visible stages advance one frame;
3. the script runs and can change the components;
4. the tree is drawn above `draw` and below the prints.

A stage is a complete `Runtime` inside another, with its storage in memory.

## Packing

`src/bundle.cpp` puts the scripts together in a bundle and attaches it to the
runtime. `src/apk.cpp` assembles and signs the APK, and `src/packages.cpp` takes
care of `mindstone pkg`.

## Decisions

The
[specification](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md)
(in Portuguese) says, rule by rule, what comes from the game's manual and what is
a decision of this project. When in doubt about the language, it is the
reference.
