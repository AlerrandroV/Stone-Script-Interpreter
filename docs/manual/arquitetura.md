# Arquitetura

<!-- arte: arquitetura 7 -->

O projeto é uma biblioteca em C++17, `stone_core`, com um programa fino para
cada lugar onde ela roda.

## Do texto à tela

| Etapa | Arquivo | Faz |
|---|---|---|
| Linhas lógicas | `src/source.cpp` | junta `^`, tira comentários, separa blocos `ascii` |
| Lexer | `src/lexer.cpp` | transforma cada linha em tokens |
| Parser | `src/parser.cpp` | monta a árvore (`include/stone/ast.hpp`) |
| Compilador | `src/compiler.cpp` | transforma a árvore em bytecode (`include/stone/bytecode.hpp`) |
| Máquina virtual | `src/vm.cpp` | executa o bytecode a cada frame |
| Interpretador | `src/interpreter.cpp` | módulos, nomes globais, conversões e comparações |
| Runtime | `src/runtime.cpp` | tela, entrada e `config`; roda os frames |

Cada script e cada função são compilados uma vez, na memória, quando rodam pela
primeira vez. Parâmetros, variáveis de função e de loop viram registradores
numerados, e as variáveis do script, posições da instância: nenhuma é
procurada pelo nome enquanto o jogo roda. Um pacote leva o texto dos scripts, não o
bytecode, que pode mudar de uma versão para outra.

## Bibliotecas nativas

| Arquivo | Conteúdo |
|---|---|
| `src/natives.cpp` | `math`, `string`, `color`, `storage` |
| `src/runtime.cpp` | `draw`, `config`, `mouse`, `keyboard`, `touch`, `web`… |
| `src/ui.cpp` | a `ui` |
| `src/advanced_math.cpp` | a [matemática](matematica.md) avançada |
| `src/audio_library.cpp` | o objeto `audio`, com `src/synth.cpp` (ondas e timbres) e `src/audio.cpp` (WAV e mixer) |
| `src/image.cpp` | o objeto `image`. Quem converte as [imagens](imagens.md) é `src/image_convert.cpp`, que não vai nos jogos |
| `src/file_library.cpp` | o objeto [`file`](ferramentas.md): a pasta do programa, de onde um script não sai |
| `src/http_library.cpp` | o objeto [`http`](rede.md) e a fila de pedidos (`src/http.cpp`). Quem fala com a rede é cada sistema: `src/http_curl.cpp` nos computadores, `web/shell.html` no navegador e `GameNetwork.kt` no Android |
| `src/json_library.cpp` | os objetos do [JSON](json.md) |
| `src/lua_bridge.cpp` | a ponte com o Lua |

Um objeto nativo é um `HostObject`: um mapa de propriedades e outro de
funções. O teste do manual lê esses mapas para saber o que precisa estar
documentado.

## Onde roda

| Programa | Arquivos |
|---|---|
| Terminal | `src/terminal_runner.cpp`, `src/terminal_posix.cpp`, `src/terminal_windows.cpp` |
| Janela | `src/window_runner.cpp` (SDL3) |
| Navegador | `src/web_runner.cpp` e `web/shell.html` |
| Android, a tela do jogo | `android/player/` (Kotlin, com o núcleo por JNI) |
| Android, os jogos gerados | `android/game/`: só a tela do jogo |
| Android, a IDE | `android/app/`: projetos, editor, versões, GitHub e terminal |
| Android, a tela do terminal | `android/terminal/`: compila as bibliotecas de terminal do Termux |

Cada um entrega a entrada ao `Runtime`, pede um frame e mostra a grade
resultante. A janela e o navegador desenham com a mesma fonte bitmap, um
recorte da GNU Unifont.

O `Mixer` soma os sons e cada programa leva o resultado à saída: SDL3 no
computador, `AudioTrack` no Android e Web Audio no navegador.

## A ui

A `Ui` é uma árvore de nós. A cada frame:

1. a entrada vai para o componente sob o ponteiro, e as funções de aviso são
   chamadas;
2. os palcos visíveis avançam um frame;
3. o script roda e pode mudar os componentes;
4. a árvore é desenhada acima do `draw` e abaixo dos prints.

Um palco é um `Runtime` completo dentro de outro, com storage em memória.

## Empacotar

`src/bundle.cpp` junta os scripts num pacote e o anexa ao runtime.
`src/apk.cpp` monta e assina o APK, e `src/packages.cpp` cuida do
`mindstone pkg`.

## Decisões

A [especificação](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md)
diz, regra por regra, o que vem do manual do jogo e o que é decisão do projeto.
Em caso de dúvida sobre a linguagem, ela é a referência.
