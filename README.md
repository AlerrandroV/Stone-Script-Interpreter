# Stone Script Interpreter

[![CI](https://github.com/AlerrandroV/Stone-Script-Interpreter/actions/workflows/ci.yml/badge.svg)](https://github.com/AlerrandroV/Stone-Script-Interpreter/actions/workflows/ci.yml)

Interpretador independente, em C++17, para a linguagem StoneScript do
Stone Story RPG. O programa se chama `mindstone`: ele roda scripts no terminal
e tem um console interativo.

Projeto de fã, sem vínculo com a Martian Rex. Não inclui código nem assets do
jogo. A implementação segue a especificação em [`docs/SPEC.md`](docs/SPEC.md),
escrita a partir do manual público da linguagem.

**Manual completo:** <https://alerrandrov.github.io/Stone-Script-Interpreter/>,
um site cuja interface inteira é um programa em StoneScript. Os textos estão em
[`docs/manual/`](docs/manual/README.md) e também se leem no GitHub, em
português, [inglês](docs/manual/en/README.md),
[espanhol](docs/manual/es/README.md) e [russo](docs/manual/ru/README.md).

## Baixar

**[Baixar o app para Android (APK)](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk)**: editor, console,
terminal, versões e GitHub para fazer jogos inteiros no celular.

| Sistema | Arquivo |
|---|---|
| Android 7 ou mais novo | [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk) |
| Windows 10, 11 | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-arm64.tar.gz) · [Intel](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-x86_64.tar.gz) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-arm64.tar.gz) · [armv7](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-armv7.tar.gz) · [i386](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-i386.tar.gz) · [riscv64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-riscv64.tar.gz) · [ppc64le](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-ppc64le.tar.gz) · [s390x](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-s390x.tar.gz) |
| Navegador | [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) |

São os arquivos da última versão. As anteriores e o `SHA256SUMS` estão nos
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases). Cada
passo está no [manual](docs/manual/instalacao.md)
([English](docs/manual/en/instalacao.md), [Español](docs/manual/es/instalacao.md),
[Русский](docs/manual/ru/instalacao.md)).

## Instalação

```sh
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Ou, a partir de um clone do repositório, `./install.sh`.

O script primeiro procura o binário pronto do último Release para o seu
sistema e arquitetura. Ele confere o checksum e testa se o binário roda na
sua máquina antes de instalar. Se não houver binário para a sua plataforma, ou
se ele não funcionar (por exemplo, numa distribuição antiga demais ou com
musl), o script compila a partir do código-fonte. Para isso precisa de um
compilador C++17, CMake 3.16+ e, se você não tiver clonado o repositório, git.

Tudo vai para `~/.local`, sem precisar de root:

- `~/.local/bin/mindstone`
- `~/.local/share/mindstone/examples/` (jogos de exemplo)
- `~/.local/share/doc/mindstone/` (README e especificação)

Se `~/.local/bin` não estiver no seu `PATH`, o script mostra a linha para
adicionar ao `~/.bashrc`. Outras opções:

```sh
./install.sh --prefix /usr/local   # para todos os usuários (pede a senha do sudo)
./install.sh --version v0.1.0      # uma versão específica
./install.sh --from-source         # compila mesmo que haja binário pronto
./install.sh --uninstall           # remove (os dados salvos pelos jogos ficam)
./install.sh --help
```

Com `curl … | bash`, as opções vão depois de `bash -s --`, como em
`curl -fsSL … | bash -s -- --prefix /usr/local`.

### Binários prontos

Cada execução do CI compila e testa o `mindstone` nestas plataformas:

| Sistema | Arquiteturas |
|---|---|
| Linux | x86_64, arm64, armv7, i386, riscv64, ppc64le, s390x |
| macOS | arm64 (Apple Silicon), x86_64 (Intel) |
| Windows 10 e 11 | x86_64, arm64 |

Os binários de Linux precisam da glibc 2.35 ou mais nova (Ubuntu 22.04,
Debian 12, Fedora 36 e posteriores; riscv64 e s390x precisam da glibc 2.41,
como no Debian 13) e da readline. A biblioteca C++ já vem embutida.

Quando a versão no `CMakeLists.txt` muda na `main` e todos os testes passam, o
workflow `release.yml` publica um Release com os binários, o APK assinado, a
página web e um `SHA256SUMS`. É de lá que o `install.sh` baixa.

### Termux (Android)

No [Termux](https://termux.dev) o `install.sh` compila no próprio aparelho e
instala na pasta do Termux. Os jogos rodam no terminal, sem janela nem som:

```sh
pkg install cmake clang make git readline
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

### Windows

O `install.sh` é só para Linux, macOS e Termux. No Windows, baixe o
`mindstone-windows-x86_64.zip` (ou `-arm64`) do último Release
e extraia onde quiser. O `mindstone.exe` fica em `bin\` e
não precisa de mais nada instalado. Rode no Windows Terminal ou no console
do Windows (Windows 10 ou mais novo):

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

No Windows, teclado e mouse são lidos direto do console, então o momento em
que uma tecla é solta é exato. O `storage` fica em
`%LOCALAPPDATA%\mindstone\`.

Para compilar, com o Visual Studio 2022 (ou as Build Tools) e o CMake:

```bat
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

### Compilar sem instalar

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
```

## Uso

```sh
./build/mindstone                     # abre o console
./build/mindstone examples/snake.ss   # roda um jogo no terminal (Esc sai)
./build/mindstone examples/cripta.ss  # tiro em primeira pessoa, com som (terminal 120x37)
./build/mindstone --window examples/cripta.ss  # o mesmo jogo numa janela
./build/mindstone --window examples/blocos.ss  # peças que caem, desenhadas ponto a ponto em braille
./build/mindstone --window examples/noticias.ss  # as últimas versões, buscadas no GitHub (http e json)
./build/mindstone examples/ilha.ss    # mapa sem fim, com as funções de math da SPEC 14.2
./build/mindstone examples/sons.ss    # efeitos e música feitos de números (audio, SPEC 14.3)
./build/mindstone image foto.png --width 60  # uma imagem vira um script que a desenha (SPEC 14.4)
./build/mindstone --check jogo.ss     # só verifica a sintaxe
./build/mindstone --help              # todas as opções
```

Teclas: setas ou WASD; Enter/Espaço = `primary`; X = `back`; Q/E =
`ability1`/`ability2`; Z/C = `bumpL`/`bumpR`. O mouse também funciona: os
scripts o leem com `mouse` e `input.x`/`input.y`, e o botão esquerdo conta
como toque (seções 15.7 e 15.8 da especificação).

### Configuração do jogo

O script define a tela pelo objeto `config`, normalmente no topo:

```
config.title = "Meu jogo"
config.width = 40        // colunas
config.height = 20       // linhas
config.fps = 30          // frames por segundo
config.orientation = horizontal   // ou vertical (para a versão de celular)
config.background = #101018
config.border = true
```

Detalhes e faixas de valores na seção 15 da especificação.

### Console

Digite código StoneScript. Uma expressão sozinha mostra o valor; blocos (`?`,
`func`, `for`) terminam com uma linha vazia.

```
» 1 + 2
3
» func Ola(n)
…   return "Olá, " + n + "!"
…
» Ola(Ana)
"Olá, Ana!"
» .run examples/snake.ss
```

Comandos: `.help`, `.vars`, `.config`, `.load ARQUIVO`, `.run ARQUIVO`,
`.reset`, `.clear`, `.quit`.

### Rodar sem terminal

`--frames N` roda N frames e imprime a tela final como texto. Com `--press
F:AÇÃO`, uma tecla é apertada no frame F. Serve para testes automáticos:

```sh
./build/mindstone --frames 40 --press 10:down examples/snake.ss
```

## Lua

O `mindstone` traz o Lua 5.4 embutido, no PC, no app Android e na página web.
Um script StoneScript pode usar código Lua, e o Lua pode ler e mudar o script:

```
var pontos = 0
var util = lua.Import("util")               // util.lua, na pasta do jogo
lua.Run("stone.pontos = stone.pontos + 1")  // a cada frame, como o resto do script
>`0,0,soma @util.soma(2, 3)@ pontos @pontos@ recorde @util.recorde()@
```

```lua
-- util.lua
local M = {}
function M.soma(a, b) return a + b end
function M.recorde() return stone.storage.Get("recorde", 0) end
return M
```

Listas do Lua viram arrays e vice-versa; as outras tabelas viram objetos.
No console, `.lua CÓDIGO` roda uma linha de Lua. Pacotes Lua também se
instalam com `mindstone pkg` (por exemplo `mindstone pkg install json`). Os
detalhes estão na seção 14.1 de [`docs/SPEC.md`](docs/SPEC.md).

## Pacotes

`mindstone pkg` instala bibliotecas de StoneScript, como o `pip` ou o
`luarocks`. Os pacotes ficam num índice no GitHub
([`registry/`](registry/README.md) deste repositório), e cada arquivo é
conferido pelo SHA-256.

```sh
mindstone pkg search            # lista os pacotes
mindstone pkg info caixa        # versões, dependências e arquivos
mindstone pkg install caixa     # instala caixa e o que ele usa (texto)
mindstone pkg install json      # um pacote em Lua: lua.Import("json")
mindstone pkg list              # o que está instalado
mindstone pkg update            # atualiza tudo
mindstone pkg remove caixa
```

Os pacotes vão para `packages/` na pasta atual, e `packages.cfg` guarda o que
o projeto usa: quem baixar o projeto roda `mindstone pkg install` e recebe os
mesmos pacotes. No script:

```
var caixa = import caixa        // packages/caixa/main.ss
>`2,1,@caixa.Topo(20)@
>`2,2,@caixa.Meio("Pontos: 10", 20)@
>`2,3,@caixa.Base(20)@
```

Com `-g`, o pacote vai para a pasta global do `mindstone`, que vale para
todos os projetos. `mindstone build` coloca os pacotes usados dentro do jogo.
Para baixar, o `mindstone` usa o `curl` do sistema, que vem no Linux, no macOS
e no Windows 10 ou mais novo. No app Android, o terminal também tem
`mindstone pkg`. Para publicar um pacote, veja
[`registry/README.md`](registry/README.md).

## Distribuir um jogo

`mindstone build` gera um executável com o jogo dentro. Quem recebe só abre
o arquivo; não precisa instalar o `mindstone` nem ter os scripts. O jogo abre
numa **janela** própria (com teclado, mouse, toque e controle), ou no terminal
se não houver display; com `--terminal`, abre sempre no terminal. Para macOS,
o build gera um app (`Nome.app`) que abre com dois cliques no Finder. Com o
APK do MindStone como runtime, gera um app Android ([abaixo](#android)); com
o runtime web, uma página que roda no navegador, inclusive no iPhone
([abaixo](#web-iphone-e-ipad)).

```sh
./build/mindstone build examples/cripta.ss              # gera examples/cripta
./build/mindstone build jogo.ss --name "Meu Jogo" -o MeuJogo
```

O build leva junto o script e todos os que ele importa com `import` e `new`,
procurando nas mesmas pastas que o interpretador (inclusive `-I`). Scripts
com erro de sintaxe são recusados antes de gerar o arquivo. O jogo pronto
aceita só as opções de execução (`--frames`, `--seed`, `--no-storage`…) e
guarda o `storage` em `~/.local/share/mindstone/games/NOME/` (no Windows,
`%LOCALAPPDATA%\mindstone\games\NOME\`), separado dos outros jogos. Para
Windows, o arquivo gerado sempre termina em `.exe`.

Nada é compilado: o build copia o próprio `mindstone` e anexa os scripts no
fim. Por isso dá para gerar o jogo de **outro sistema** a partir do seu,
passando o `mindstone` daquele sistema (de um Release ou dos artifacts do
CI):

```sh
./build/mindstone build jogo.ss --runtime mindstone-macos-arm64/bin/mindstone -o jogo-mac
```

O app de macOS não é assinado com um Developer ID. Se o macOS recusar um app
baixado da internet, abra com o botão direito → Abrir, ou rode
`xattr -dr com.apple.quarantine Nome.app`. Para distribuir sem esse aviso,
assine e notarize o app com a sua conta da Apple (`codesign` e `notarytool`).

### Web, iPhone e iPad

Com o runtime web (`mindstone-web.html`, do Release ou dos artifacts do CI)
o build gera **uma página HTML** com o jogo, que abre em qualquer navegador
atual: no computador, no Android e no iPhone/iPad. É um arquivo só, sem
servidor: abre com dois cliques, e serve para mandar a alguém ou hospedar
(GitHub Pages, itch.io como "HTML", qualquer site).

```sh
./build/mindstone build jogo.ss --name "Meu Jogo" --runtime mindstone-web.html
# gera jogo.html
```

- **Controles:** teclado, mouse, toque (vários dedos) e controles pela
  Gamepad API, com os mesmos nomes da janela e do Android.
- **Storage:** fica no navegador (IndexedDB), separado por jogo; some se o
  usuário apagar os dados do site.
- **iPhone e iPad:** não há app nativo (instalar um app de iOS fora da App
  Store exige uma conta paga de desenvolvedor da Apple). Hospede a página
  num site `https`, abra no Safari e use Compartilhar → **Adicionar à Tela
  de Início**: o jogo ganha ícone e abre em tela cheia, como um app.
- Aberto sem jogo, o `mindstone-web.html` pede um script `.ss` do disco e o
  roda (para jogos com `import` ou sons, abra todos os arquivos juntos).

Para compilar o runtime web, instale o [Emscripten](https://emscripten.org)
e rode `emcmake cmake -S . -B build-web && cmake --build build-web`; sai
`build-web/mindstone-web.html`.

### Android

Com o APK do app MindStone (`mindstone-android.apk`, do Release ou dos
artifacts do CI) como runtime, o build gera um **app Android** só com o jogo:
abre direto em tela cheia, com o nome do jogo embaixo do ícone, e instala ao
lado do MindStone e de outros jogos. Não precisa do SDK do Android nem de
Java: o `mindstone` mesmo monta e assina o APK. No celular, o próprio app faz
isso em **Gerar jogo** (veja [`android/README.md`](android/README.md#gerar-jogo)).

```sh
./build/mindstone build jogo.ss --name "Meu Jogo" --runtime mindstone-android.apk
# gera jogo.apk; instale com adb install jogo.apk ou copie para o celular
```

- **Assinatura:** sem `--key`, o APK é assinado com uma chave do `mindstone`,
  criada no primeiro uso em `~/.local/share/mindstone/android-key.pem` (no
  Windows, `%LOCALAPPDATA%\mindstone\`). Guarde uma cópia: o Android só aceita
  uma atualização do jogo assinada com a mesma chave. Para usar a sua chave
  do `keytool`, converta para PEM sem senha e passe com `--key`:
  `openssl pkcs12 -in chave.p12 -nodes -out chave.pem` (de um `.jks`, antes
  `keytool -importkeystore -srckeystore chave.jks -destkeystore chave.p12
  -deststoretype PKCS12`). Só chaves RSA.
- **Tamanho:** o jogo leva só o que usa. O Cripta fica com 0,8 MB, e Lua, que
  só entra se algum script usar, custa mais 0,3 MB. Uma linha
  `processors = arm64` num `project.cfg` ao lado do script tira o motor dos
  celulares de 32 bits e deixa o jogo com metade do tamanho. Com um APK do
  MindStone de até a versão 0.1.0.59, o jogo sai como antes, com quase 10 MB.
- **Identificador:** o pacote do app é `io.github.mindstone.game.NOME`
  (`--package com.seunome.jogo` para escolher). Mudar o pacote ou a chave
  cria outro app.
- **Ícone:** `--icon imagem.png`, um PNG quadrado (432x432 basta). Sem ele, fica
  o do MindStone.
- **Permissões:** o jogo não pede nenhuma, nem a de internet que o MindStone usa
  para os pacotes.
- **Versão:** a do runtime, ou `--version-code N --version-name 1.2`. Cada
  atualização precisa de um `--version-code` maior ou igual ao anterior.

O APK sai alinhado e assinado com o APK Signature Scheme v2 (Android 7.0 ou
mais novo, o mínimo do app). Para publicar na Play Store ainda é preciso
gerar um AAB, o que o `mindstone` não faz.

### Janela

A janela usa o SDL3, baixado e compilado junto pelo CMake (precisa de
internet na primeira configuração). No Linux, instale antes os cabeçalhos
que o SDL usa:

```sh
sudo apt install libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols \
  libegl1-mesa-dev libgles2-mesa-dev libdrm-dev libgbm-dev libudev-dev libdbus-1-dev libdecor-0-dev \
  libasound2-dev libpulse-dev
```

O binário não depende dessas bibliotecas para rodar: o SDL as carrega só
quando uma janela é aberta. Para compilar sem a janela, use
`cmake -DMINDSTONE_WINDOW=OFF`. A fonte é um recorte da GNU Unifont (licença
OFL 1.1, veja [`third_party/unifont`](third_party/unifont/README.md)).

## App para Android

A pasta [`android/`](android/README.md) tem o app MindStone: projetos com pastas,
abas, histórico de versões com git, envio ao GitHub e exportação em `.zip`, editor com cores de sintaxe e verificação de erros, console StoneScript,
terminal com os comandos `mindstone run/check/edit/build`, geração do jogo como
app Android ou página web e tela de jogo controlada por teclado físico, controle (como o DualShock 4) ou toque. Ele usa o mesmo
núcleo C++ do `mindstone`, e os scripts podem ler teclas, botões e dedos
diretamente com `keyboard`, `gamepad` e `touch`, uma extensão da linguagem.

O CI gera o APK a cada push na `main`. Para que cada versão nova atualize por
cima da anterior, o APK é assinado sempre com a mesma chave; veja como criá-la
em [`android/README.md`](android/README.md#assinatura-fixa-para-atualizar-sem-desinstalar).

## Contribuir

Comece por [Como contribuir](docs/manual/contribuir.md). `tools/check.sh` confere
tudo antes de enviar. O objetivo e os limites do projeto estão em
[`PRODUCT.md`](PRODUCT.md), o visual em [`docs/design.md`](docs/design.md) e as
verificações em [`docs/quality.md`](docs/quality.md). Agentes de IA leem
[`AGENTS.md`](AGENTS.md); as ferramentas estão em [`docs/setup.md`](docs/setup.md).

## Limitações conhecidas

- O estado de combate do jogo (`hp`, `foe`, `item`…) não existe fora do
  Stone Story. Scripts que dependem dele dão erro dizendo qual nome falta.
- Ainda não implementados: `music`, `ambient`, `BigNumber` e funções de
  `key` como `key.Bind`.
- Em terminais de Linux e macOS sem o protocolo de teclado do kitty, o momento
  em que uma tecla é solta é estimado (seção 15.3 da especificação).
- As mensagens de erro do interpretador estão em inglês.

## Estado

- [x] Especificação (`docs/SPEC.md`)
- [x] Parser
- [x] Interpretador e biblioteca padrão
- [x] Runtime de terminal e console (`mindstone`)
- [x] Runtime com janela (SDL3) e `mindstone build` com app de macOS
- [x] `mindstone build` com APK de Android assinado
- [x] Runtime web (WebAssembly) e `mindstone build` com página HTML (web, iPhone, iPad)
- [x] `ui`, com rolagem, listas, tabelas e palcos
- [x] Manual e site em StoneScript (`docs/manual/`, `site/`)
- [ ] Namespaces específicos do jogo
- [x] App para Android (`android/`)
