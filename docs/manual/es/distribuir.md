# Generar un ejecutable

<!-- arte: distribuir 7 -->

```sh
mindstone build juego.ss --name "Mi Juego" -o MiJuego
```

Sale un solo archivo, con el juego dentro. Quien lo recibe lo abre y juega, sin
instalar `mindstone`. El juego se abre en una ventana, con teclado, ratón, toque y
mando; con `--terminal`, se abre en la terminal.

El build lleva el script y todo lo que importa con `import`, `new`,
`lua.Import("…")` y `require("…")`, paquetes incluidos. Un error de sintaxis
cancela la generación.

## Archivos de texto

Un archivo escrito con la ruta completa, como en
[`file.Read("creditos.txt")`](arquivos.md#leer-archivos-de-texto), va solo. Si no
existe, el build avisa.

Cuando la ruta se forma durante el juego, como en
`file.Read("niveles/" + n + ".txt")`, di qué hay que llevar en el archivo
`project.cfg`, en la carpeta del proyecto:

```
add = niveles, creditos.txt
```

o en la línea de comandos:

```sh
mindstone build juego.ss --add niveles --add creditos.txt
```

Una carpeta lleva todo lo que tiene, menos los archivos ocultos. La ruta es la
misma que usa el script en `file.Read`.

## Sonidos

Los WAV escritos en [`audio.Load("…")`](som.md#archivos-wav) también van solos.

## Para otro sistema

No se compila nada: el build copia un `mindstone` y le añade el juego. Para
generar el juego de otro sistema, dale el `mindstone` de ese sistema, descargado
de las
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases) o de
los artefactos del CI:

| Destino | `--runtime` | Resultado |
|---|---|---|
| Linux | `bin/mindstone` de Linux | ejecutable |
| Windows | `mindstone.exe` | `.exe` |
| macOS | `bin/mindstone` de macOS | `.app` |
| [Android](android.md) | `mindstone-VERSIÓN.apk` | `.apk` firmado |
| [Navegador](web.md) | `mindstone-web.html` | `.html` |

> [!WARNING]
> La Release 0.1.0 es anterior a `build`, y sus runtimes se rechazan. Usa los de la
> próxima versión o los artefactos del CI.

## macOS

La app sale sin la firma de desarrollador de Apple. Si macOS rechaza una app
descargada, usa clic derecho → Abrir, o:

```sh
xattr -dr com.apple.quarantine MiJuego.app
```

Para compartirla sin este aviso, fírmala y notarízala con tu cuenta de Apple.

## Los datos del juego

El [storage](dados.md#dónde-se-guarda) de cada juego está en una carpeta con su
nombre. Cambiar `--name` hace que el juego empiece sin los datos antiguos.
