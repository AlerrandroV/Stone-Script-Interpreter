# Installation

<!-- arte: instalar 7 -->

## Linux and macOS

```sh
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

The script downloads the ready-made binary of the latest Release for your
system, checks the checksum and tests that it runs. If there is no binary for
your machine, or it does not work, the script builds from source. That needs a
C++17 compiler, CMake 3.16 or newer, and git.

Everything goes to `~/.local`, without root:

| Folder | Contents |
|---|---|
| `~/.local/bin/mindstone` | the program |
| `~/.local/share/mindstone/examples/` | example games |
| `~/.local/share/doc/mindstone/` | documentation |

If `~/.local/bin` is not in your `PATH`, the installer shows the line missing
from your `~/.bashrc`.

### Installer options

```sh
./install.sh --prefix /usr/local   # for every user (uses sudo)
./install.sh --version v0.1.0      # a specific version
./install.sh --from-source         # build even if there is a binary
./install.sh --uninstall           # remove; the games' data stays
```

With `curl … | bash`, the options go after `bash -s --`:

```sh
curl -fsSL URL | bash -s -- --prefix /usr/local
```

## Windows

1. Download `mindstone-windows-x86_64.zip` (or `-arm64`) from the
   [latest Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases)
   or from the CI artifacts.
2. Extract it wherever you like. The program is `bin\mindstone.exe` and needs
   nothing else installed.
3. Run it in Windows Terminal or in the console of Windows 10 or newer:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

Install the APK `mindstone-VERSION.apk`. The app has an editor, a console, a
terminal and the example games. See [Android](android.md).

## Browser

There is nothing to install: open `mindstone-web.html` and choose a `.ss`
script from your disk. See [Browser](web.md).

## Systems with a ready-made binary

| System | Architectures |
|---|---|
| Linux | x86_64, arm64, armv7, i386, riscv64, ppc64le, s390x |
| macOS | arm64 (Apple Silicon), x86_64 (Intel) |
| Windows 10 and 11 | x86_64, arm64 |

The Linux binaries need glibc 2.35 or newer (2.41 on riscv64 and s390x) and
readline.

> [!NOTE]
> This manual follows the `main` branch. What is new there, such as `ui`,
> reaches the binaries in the next Release. To use it now, build the project.

## Building from source

```sh
git clone https://github.com/AlerrandroV/Stone-Script-Interpreter
cd Stone-Script-Interpreter
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
./build/mindstone examples/hello.ss
```

The window uses SDL3, which CMake downloads and builds. On Linux it needs some
system headers, listed in [Contributing](contribuir.md#setting-up).
To build without the window, use `cmake -S . -B build -DMINDSTONE_WINDOW=OFF`.

## Next step

Make your [first game](primeiro-jogo.md).
