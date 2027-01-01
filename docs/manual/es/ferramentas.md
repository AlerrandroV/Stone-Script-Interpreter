# Herramientas y archivos

<!-- arte: ferramentas 7 -->

StoneScript también sirve para programas que no son juegos: un script puede recibir
argumentos, escribir la respuesta en la terminal y ocuparse de archivos.

## Argumentos

Las palabras después del nombre del script llegan en `sys.args`, una lista de textos:

```sh
mindstone --text suma.ss 20 22
```

```stonescript trecho
// suma.ss
var total = 0
for a : sys.args
  total = total + int.Parse(a)
>@total@
```

- Sin argumentos, la lista está vacía. `sys.args.Count()` dice cuántos llegaron.
- Un argumento con espacios va entre comillas: `"Ana Maria"`.
- Las opciones de `mindstone` también valen después del nombre del script. Para
  enviar al script algo que empieza con `-`, escribe `--` antes: `suma.ss -- -5 3`.
- Los juegos generados con [`build`](distribuir.md) reciben argumentos igual.

## Programas sin pantalla

Con `--text`, el script se ejecuta **una vez** y termina. Cada `>` se convierte en una
línea en la terminal, y las posiciones y los colores se ignoran: ``>`1,1,#red,hola``
escribe `hola`.

- Si hay pedidos de [red](rede.md), el script sigue, frame a frame, hasta que llegan
  las respuestas. `loc.Leave()` termina antes.
- Un error de ejecución va a la salida de error, y el código de salida es 1.
- La salida puede ir a un archivo: `mindstone --text suma.ss 1 2 > total.txt`.
- `mindstone build --text suma.ss` genera un programa así.

## Leer lo que se escribe

`sys.ReadLine("¿Nombre? ")` muestra la pregunta, espera a que la persona escriba y
devuelve la línea como texto. La pregunta es opcional.

```stonescript trecho
// adivina.ss
var secreto = rng % 100 + 1
var intento
for i = 1 .. 7
  intento = int.Parse(sys.ReadLine("De 1 a 100: "))
  ?intento = secreto
    >¡Acertaste!
    break
  ?intento < secreto
    >Es mayor
  :
    >Es menor
```

- Cuando la entrada se acaba, devuelve `null`. Ocurre al final de un archivo, en
  `mindstone --text contar.ss < nombres.txt`, o con Ctrl+D en la terminal.
- Solo funciona con `--text`. En un juego, devuelve `null` sin esperar: usa un
  [campo de texto](interface.md).

## Leer y escribir

| Función | Hace |
|---|---|
| `file.Read(ruta)` | devuelve el texto del archivo, o `null` si no existe; hasta 16 MB |
| `file.Write(ruta, texto)` | escribe, en lugar de lo que había |
| `file.Append(ruta, texto)` | añade al final |
| `file.Exists(ruta)` | dice si el archivo existe |
| `file.Size(ruta)` | el tamaño en bytes |
| `file.Modified(ruta)` | cuándo cambió, como `"2027-01-31 08:05:00"` |
| `file.List()`, `file.List(carpeta)` | los nombres, en orden; los de carpetas terminan en `/` |
| `file.IsFolder(ruta)` | dice si es una carpeta |
| `file.MakeFolder(ruta)` | crea la carpeta |
| `file.Copy(de, a)` | copia un archivo o una carpeta entera |
| `file.Move(de, a)` | mueve o cambia el nombre |
| `file.Delete(ruta)` | borra un archivo o una carpeta vacía |
| `file.Delete(carpeta, true)` | borra la carpeta con todo lo que contiene |
| `file.Export(ruta)` | deja que la persona elija dónde guardar una copia; `false` si no hay cómo |

- `Write`, `Append`, `Copy` y `Move` crean las carpetas que faltan.
- `Copy` y `Move` nunca reemplazan: si el destino ya existe, devuelven `false`.
  `Delete` también devuelve si funcionó.
- No poder escribir con `Write`, `Append` o `MakeFolder` es un error de ejecución.
- `file.Export` abre la ventana de guardar en el ordenador, la pantalla de archivos en
  Android y una descarga en el navegador. En programas de texto, devuelve `false`.

`file.Write` escribe en cada frame si queda suelto en el script de un juego. Ponlo
dentro de una condición.

## La carpeta del programa

Las rutas usan `/` y son siempre relativas a una carpeta. El script no sale de ella:
`..`, las rutas absolutas y los enlaces hacia fuera son errores.

- **Sin opción**, es una carpeta propia del programa, guardada con
  [sus datos](dados.md#dónde-se-guarda). Funciona en todos los sistemas, y también en
  un juego.
- **Con `--files CARPETA`**, es la carpeta que elijas. Así trabaja un script con tus
  archivos: `--files .` es la carpeta actual.

Cuidado: con `--files`, el script puede cambiar y borrar todo lo que hay en esa
carpeta. Úsalo solo con un script en el que confíes.

`Read`, `Exists`, `Size`, `Copy` y `Export` también encuentran los archivos que
[vienen con el programa](arquivos.md#leer-archivos-de-texto) y los que trajo
[`http.Download`](rede.md). Esos nunca cambian: escribir con el mismo nombre crea una
copia en la carpeta del programa, y desde entonces vale esa copia.

## Un ejemplo

Cambia una palabra por otra en todos los `.txt` de una carpeta, y guarda el original:

```stonescript trecho
// cambiar.ss
var nuevo
for nombre : file.List()
  ?nombre = ".txt"
    nuevo = string.Join(sys.args[1], string.Split(file.Read(nombre), sys.args[0]))
    ?file.Copy(nombre, "antes/" + nombre)
      file.Write(nombre, nuevo)
      >@nombre@ listo
```

```sh
mindstone --text --files ~/notas cambiar.ss gato perro
```

## En el móvil

La terminal de la [app Android](ide-android.md#terminal-y-consola) acepta las mismas
opciones: `mindstone run --text --files . suma.ss 20 22`. Lo que escribas mientras el
programa se ejecuta va a `sys.ReadLine`. Sin `--text`, el script se
abre como juego y también recibe los argumentos. Los caracteres como `*` no se
convierten allí en listas de archivos.
