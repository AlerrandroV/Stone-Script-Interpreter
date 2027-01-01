# Generar un ejecutable

<!-- arte: distribuir 7 -->

```sh
mindstone build juego.ss --name "Mi Juego" -o MiJuego
```

Sale un solo archivo, con el juego dentro. Quien lo recibe lo abre y juega, sin
instalar `mindstone`. El juego se abre en una ventana, con teclado, ratón, toque y
mando; con `--terminal`, se abre en la terminal. Con `--text`, sale un programa
[sin pantalla](ferramentas.md#programas-sin-pantalla).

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
generar el juego de otro sistema, dale el `mindstone` de ese sistema, que se descarga en
[Instalación](instalacao.md#descargar):

| Destino | `--runtime` | Resultado |
|---|---|---|
| Linux | `bin/mindstone` de Linux | ejecutable |
| Windows | `mindstone.exe` | `.exe` |
| macOS | `bin/mindstone` de macOS | `.app` |
| [Android](android.md) | `mindstone-android.apk` | `.apk` firmado |
| [Navegador](web.md) | `mindstone-web.html` | `.html` |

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
