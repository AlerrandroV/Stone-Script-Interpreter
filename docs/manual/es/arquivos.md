# Varios archivos

Un juego se puede dividir en archivos. Cada uno tiene sus propias variables y
funciones.

## import

`import` carga un archivo y devuelve siempre **el mismo objeto**. El archivo se
ejecuta en cada frame, junto con el script que lo importó:

```stonescript trecho
var util = import util           // util.ss, en la misma carpeta
var enemigos = import juego/enemigos

>`1,1,@util.Marco("hola")@
enemigos.velocidad = 2
```

Las funciones y variables del nivel exterior del archivo pasan a ser miembros:
`util.Marco`, `enemigos.velocidad`.

## new

`new` crea un **objeto nuevo** cada vez. El archivo se ejecuta una sola vez, al
crearlo:

```stonescript trecho
// bola.ss
var x = 0
var y = 0
func Mover(dx)
  x = x + dx
func ToString()
  return "bola en " + x + "," + y
```

```stonescript trecho
// main.ss
var a = new bola
var b = new bola
a.Mover(1)
b.Mover(2)
>`1,1,@a@
>`1,2,@b@
```

`ToString()` dice cómo se ve el objeto cuando se convierte en texto.

| | `import` | `new` |
|---|---|---|
| Objetos | uno solo | uno nuevo cada vez |
| El cuerpo se ejecuta | en cada frame | una vez |
| Sirve para | bibliotecas, pantallas | enemigos, disparos |

## Dónde se buscan los archivos

En este orden:

1. la carpeta del script que importa;
2. la carpeta del script principal;
3. sus subcarpetas `Stonescript` y `packages`;
4. las carpetas pasadas con `-I`;
5. la carpeta global de [paquetes](pacotes.md).

En cada una, `import nombre` prueba `nombre.ss`, `nombre.txt`, `nombre.stone` y
`nombre/main.ss`. Importar en círculo es un error.

## Leer archivos de texto

`file.Read` devuelve el contenido de un archivo de texto de las mismas carpetas,
o `null` si no existe. `file.Exists` solo dice si existe:

```stonescript trecho
var NL = ascii


asciiend
var nivel = string.Split(file.Read("niveles/1.txt"), NL)
```

La ruta usa `/`, es relativa y no puede tener `..`. Para escribir, mira
[Herramientas y archivos](ferramentas.md#leer-y-escribir). Al generar el juego, los archivos cuya ruta
completa está escrita en el script van con él solos; para los demás, mira
[Archivos de texto](distribuir.md#archivos-de-texto).
