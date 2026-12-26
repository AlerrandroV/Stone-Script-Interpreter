# Instalación

<!-- arte: instalar 7 -->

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

1. Descarga `mindstone-windows-x86_64.zip` (o `-arm64`) de la
   [última Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases)
   o de los artefactos del CI.
2. Extráelo donde quieras. El programa es `bin\mindstone.exe` y no necesita nada
   más instalado.
3. Ejecútalo en Windows Terminal o en la consola de Windows 10 o más nuevo:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

Instala el APK `mindstone-VERSIÓN.apk`. La app trae editor, consola, terminal y
los juegos de ejemplo. Mira [Android](android.md).

## Navegador

No hay nada que instalar: abre `mindstone-web.html` y elige un script `.ss` de
tu disco. Mira [Navegador](web.md).

## Sistemas con binario listo

| Sistema | Arquitecturas |
|---|---|
| Linux | x86_64, arm64, armv7, i386, riscv64, ppc64le, s390x |
| macOS | arm64 (Apple Silicon), x86_64 (Intel) |
| Windows 10 y 11 | x86_64, arm64 |

Los binarios de Linux necesitan glibc 2.35 o más nueva (2.41 en riscv64 y s390x)
y readline.

> [!NOTE]
> Este manual sigue la rama `main`. Lo que es nuevo allí, como `ui`, llega a los
> binarios en la próxima Release. Para usarlo ya, compila el proyecto.

## Compilar desde el código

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
