# Instalação

<!-- arte: instalar 7 -->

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

1. Baixe `mindstone-windows-x86_64.zip` (ou `-arm64`) do
   [último Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases)
   ou dos artifacts do CI.
2. Extraia onde quiser. O programa é `bin\mindstone.exe` e não precisa de mais
   nada instalado.
3. Rode no Windows Terminal ou no console do Windows 10 ou mais novo:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

Instale o APK `mindstone-VERSÃO.apk`. O app traz editor, console, terminal e
os jogos de exemplo. Veja [Android](android.md).

## Navegador

Não há o que instalar: abra `mindstone-web.html` e escolha um script `.ss` do
disco. Veja [Navegador](web.md).

## Sistemas com binário pronto

| Sistema | Arquiteturas |
|---|---|
| Linux | x86_64, arm64, armv7, i386, riscv64, ppc64le, s390x |
| macOS | arm64 (Apple Silicon), x86_64 (Intel) |
| Windows 10 e 11 | x86_64, arm64 |

Os binários de Linux precisam da glibc 2.35 ou mais nova (2.41 em riscv64 e
s390x) e da readline.

> [!NOTE]
> Este manual acompanha a branch `main`. O que é novo nela, como a `ui`, chega
> aos binários no Release seguinte. Para usar já, compile o projeto.

## Compilar do código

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
