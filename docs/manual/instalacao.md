# Instalação

<!-- arte: instalar 7 -->

## Baixar

| Sistema | Arquivo |
|---|---|
| Android 7 ou mais novo | [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk) |
| Windows 10, 11 | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-arm64.tar.gz) · [Intel](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-x86_64.tar.gz) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-arm64.tar.gz) · [armv7](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-armv7.tar.gz) · [i386](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-i386.tar.gz) · [riscv64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-riscv64.tar.gz) · [ppc64le](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-ppc64le.tar.gz) · [s390x](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-s390x.tar.gz) |
| Navegador | [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) |

São os arquivos da última versão. As anteriores, e o `SHA256SUMS` para conferir,
estão nos [Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases). Os binários de Linux
precisam da glibc 2.35 ou mais nova (2.41 em riscv64 e s390x) e da readline.

## Linux e macOS

```sh
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

O script baixa o binário pronto do último Release para o seu sistema, confere
o checksum e testa se ele roda. Se não houver binário para a sua máquina, ou se
ele não funcionar, compila a partir do código-fonte. Nesse caso são precisos um
compilador C++17, o CMake 3.16 ou mais novo e o git.

Tudo vai para `~/.local`, sem precisar de root:

| Pasta | Conteúdo |
|---|---|
| `~/.local/bin/mindstone` | o programa |
| `~/.local/share/mindstone/examples/` | jogos de exemplo |
| `~/.local/share/doc/mindstone/` | documentação |

Se `~/.local/bin` não estiver no seu `PATH`, o instalador mostra a linha que
falta no `~/.bashrc`.

### Opções do instalador

```sh
./install.sh --prefix /usr/local   # para todos os usuários (usa sudo)
./install.sh --version v0.1.0      # uma versão específica
./install.sh --from-source         # compila mesmo que haja binário pronto
./install.sh --uninstall           # remove; os dados dos jogos ficam
```

Com `curl … | bash`, as opções vão depois de `bash -s --`:

```sh
curl -fsSL URL | bash -s -- --prefix /usr/local
```

## Windows

1. Baixe o [mindstone-windows-x86_64.zip](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip)
   (ou o [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip)).
2. Extraia onde quiser. O programa é `bin\mindstone.exe` e não precisa de mais
   nada instalado.
3. Rode no Windows Terminal ou no console do Windows 10 ou mais novo:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

1. No celular, baixe o [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk)
   e abra-o.
2. O Android pede para permitir a instalação de apps dessa fonte. Permita e
   confirme.

O app traz editor, console, terminal e os jogos de exemplo. Uma versão nova
instala por cima da anterior e mantém os projetos. Veja
[Android](android.md).

## Termux

O [Termux](https://termux.dev) é um terminal para Android. Nele o instalador
compila o mindstone no próprio aparelho, porque os binários de Linux não rodam
no Android:

```sh
pkg install cmake clang make git readline
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Tudo vai para a pasta do Termux, que já está no `PATH`: basta escrever
`mindstone`. Os testes não rodam, para a instalação ser mais rápida; `--tests`
os liga.

No Termux os jogos rodam no terminal, sem janela, som nem toque. Para isso, use
o app acima.

## Navegador

Não há o que instalar: baixe o
[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html),
abra-o e escolha um script `.ss` do
disco. Veja [Navegador](web.md).

## Compilar do código

> [!NOTE]
> Este manual acompanha a branch `main`. O que é novo nela chega aos binários na
> versão seguinte. Para usar já, compile o projeto.

```sh
git clone https://github.com/AlerrandroV/Stone-Script-Interpreter
cd Stone-Script-Interpreter
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
./build/mindstone examples/hello.ss
```

A janela usa o SDL3, que o CMake baixa e compila. No Linux, ele precisa de
alguns cabeçalhos do sistema, listados em [Como contribuir](contribuir.md#preparar-o-ambiente).
Para compilar sem janela, use `cmake -S . -B build -DMINDSTONE_WINDOW=OFF`.

## Próximo passo

Faça o seu [primeiro jogo](primeiro-jogo.md).
