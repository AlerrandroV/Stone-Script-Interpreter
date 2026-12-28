# Installation

<!-- arte: instalar 7 -->

## Download

| System | File |
|---|---|
| Android 7 or newer | [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk) |
| Windows 10, 11 | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-arm64.tar.gz) · [Intel](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-x86_64.tar.gz) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-arm64.tar.gz) · [armv7](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-armv7.tar.gz) · [i386](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-i386.tar.gz) · [riscv64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-riscv64.tar.gz) · [ppc64le](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-ppc64le.tar.gz) · [s390x](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-s390x.tar.gz) |
| Browser | [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) |

These are the files of the latest version. The earlier ones, and the
`SHA256SUMS` to check them, are in the
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases). The Linux binaries need
glibc 2.35 or newer (2.41 on riscv64 and s390x) and readline.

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

1. Download
   [mindstone-windows-x86_64.zip](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip)
   (or [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip)).
2. Extract it wherever you like. The program is `bin\mindstone.exe` and needs
   nothing else installed.
3. Run it in Windows Terminal or in the console of Windows 10 or newer:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

1. On the phone, download
   [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk)
   and open it.
2. Android asks you to allow installing apps from that source. Allow it and
   confirm.

The app has an editor, a console, a terminal and the example games. A new version
installs over the old one and keeps your projects. See [Android](android.md).

## Termux

[Termux](https://termux.dev) is a terminal for Android. There the installer
builds mindstone on the device itself, because the Linux binaries do not run on
Android:

```sh
pkg install cmake clang make git readline
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Everything goes to Termux's own folder, which is already in the `PATH`: just type
`mindstone`. The tests do not run, to make the installation faster; `--tests`
turns them on.

In Termux the games run in the terminal, with no window, sound or touch. For
those, use the app above.

## Browser

There is nothing to install: download
[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html),
open it and choose a `.ss`
script from your disk. See [Browser](web.md).

## Building from source

> [!NOTE]
> This manual follows the `main` branch. What is new there reaches the
> binaries in the next version. To use it now, build the project.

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
