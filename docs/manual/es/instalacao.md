# Instalación

<!-- arte: instalar 7 -->

## Descargar

| Sistema | Archivo |
|---|---|
| Android 7 o más nuevo | [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk) |
| Windows 10, 11 | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-arm64.tar.gz) · [Intel](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-x86_64.tar.gz) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-arm64.tar.gz) · [armv7](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-armv7.tar.gz) · [i386](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-i386.tar.gz) · [riscv64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-riscv64.tar.gz) · [ppc64le](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-ppc64le.tar.gz) · [s390x](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-s390x.tar.gz) |
| Navegador | [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) |

Son los archivos de la última versión. Las anteriores, y el `SHA256SUMS` para
comprobarlas, están en las
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases). Los binarios de Linux
necesitan glibc 2.35 o más nueva (2.41 en riscv64 y s390x) y readline.

## Linux y macOS

```sh
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

El script descarga el binario listo de la última Release para tu sistema,
comprueba la suma y prueba que funcione. Si no hay binario para tu máquina, o si
no funciona, el script compila desde el código. Para eso hacen falta un
compilador de C++17, CMake 3.16 o más nuevo y git.

Todo va a `~/.local`, sin root:

| Carpeta | Contenido |
|---|---|
| `~/.local/bin/mindstone` | el programa |
| `~/.local/share/mindstone/examples/` | juegos de ejemplo |
| `~/.local/share/doc/mindstone/` | documentación |

Si `~/.local/bin` no está en tu `PATH`, el instalador muestra la línea que falta
en tu `~/.bashrc`.

### Opciones del instalador

```sh
./install.sh --prefix /usr/local   # para todos los usuarios (usa sudo)
./install.sh --version v0.1.0      # una versión concreta
./install.sh --from-source         # compila aunque haya binario
./install.sh --uninstall           # quita; los datos de los juegos se quedan
```

Con `curl … | bash`, las opciones van después de `bash -s --`:

```sh
curl -fsSL URL | bash -s -- --prefix /usr/local
```

## Windows

1. Descarga
   [mindstone-windows-x86_64.zip](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip)
   (o [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip)).
2. Extráelo donde quieras. El programa es `bin\mindstone.exe` y no necesita nada
   más instalado.
3. Ejecútalo en Windows Terminal o en la consola de Windows 10 o más nuevo:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

1. En el móvil, descarga
   [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk)
   y ábrelo.
2. Android pide permiso para instalar apps de esa fuente. Permítelo y confirma.

La app trae editor, consola, terminal y los juegos de ejemplo. Una versión nueva
se instala encima de la anterior y conserva los proyectos. Mira
[Android](android.md).

## Termux

[Termux](https://termux.dev) es una terminal para Android. Ahí el instalador
compila mindstone en el propio dispositivo, porque los binarios de Linux no
funcionan en Android:

```sh
pkg install cmake clang make git readline
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Todo va a la carpeta de Termux, que ya está en el `PATH`: basta con escribir
`mindstone`. Las pruebas no se ejecutan, para que la instalación sea más rápida;
`--tests` las activa.

En Termux los juegos se ejecutan en la terminal, sin ventana, sonido ni pantalla
táctil. Para eso, usa la app de arriba.

## Navegador

No hay nada que instalar: descarga
[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html),
ábrelo y elige un script `.ss` de
tu disco. Mira [Navegador](web.md).

## Compilar desde el código

> [!NOTE]
> Este manual sigue la rama `main`. Lo que es nuevo allí llega a los binarios en
> la próxima versión. Para usarlo ya, compila el proyecto.

```sh
git clone https://github.com/AlerrandroV/Stone-Script-Interpreter
cd Stone-Script-Interpreter
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
./build/mindstone examples/hello.ss
```

La ventana usa SDL3, que CMake descarga y compila. En Linux necesita algunas
cabeceras del sistema, listadas en
[Contribuir](contribuir.md#preparar-el-entorno). Para compilar sin la ventana,
usa `cmake -S . -B build -DMINDSTONE_WINDOW=OFF`.

## Próximo paso

Haz tu [primer juego](primeiro-jogo.md).
