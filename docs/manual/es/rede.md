# Red

<!-- arte: rede 7 -->

`http` pide páginas y envía datos por internet: récords en línea, novedades y
niveles descargados. El juego no se detiene mientras espera la respuesta.

```stonescript trecho
var pedido = null
?loc.begin
  pedido = http.Get("https://ejemplo.com/novedades.txt")
?!pedido.done
  >`1,1,Cargando...
:?pedido.ok
  >`1,1,@pedido.text@
:
  >`1,1,Falló: @pedido.status@ @pedido.error@
```

Pide una sola vez, en `?loc.begin` o cuando el jugador toque algo. Un pedido fuera
de una condición saldría de nuevo en cada cuadro.

## Pedir

| Función | Hace |
|---|---|
| `http.Get(dirección)` | pide una página |
| `http.Post(dirección, cuerpo)` | envía un texto, u otro valor como [JSON](json.md) |
| `http.Request(método, dirección, cuerpo)` | usa otro método: `PUT`, `PATCH`, `DELETE` o `HEAD`. El cuerpo es opcional |
| `http.Download(dirección, nombre)` | guarda la respuesta en un archivo |
| `http.Encode(texto)` | prepara un texto para ir en una dirección: `"a b"` se vuelve `a%20b` |
| `http.available` | `false` donde no hay red, como en los ejemplos de este manual |

Todas, menos `Encode`, aceptan cabeceras al final: una lista de nombres y valores,
como `["Accept", "text/plain"]`, o un objeto de JSON.

## La respuesta

| Uso | Valor |
|---|---|
| `pedido.done` | `true` cuando terminó, bien o mal |
| `pedido.ok` | `true` si el sitio respondió con éxito (estado de 200 a 299) |
| `pedido.status` | el número de la respuesta, como 404; 0 si no hubo respuesta |
| `pedido.text` | el texto de la respuesta |
| `pedido.error` | lo que falló en la conexión, o vacío |
| `pedido.Json()` | la respuesta como [JSON](json.md); `null` si no es JSON, y `error` dice por qué |
| `pedido.Header(nombre)` | una cabecera de la respuesta, o `null` |
| `pedido.Cancel()` | desiste del pedido |

La falta de internet no detiene el juego: aparece en `error`. Una dirección mal
escrita en el código detiene el script con un error.

## Descargar archivos

```stonescript trecho
?loc.begin
  http.Download("https://ejemplo.com/nivel2.txt", "nivel2.txt")
?file.Exists("nivel2.txt")
  var nivel = file.Read("nivel2.txt")
```

El archivo queda junto a los [datos del juego](dados.md), y `file.Read` y
`audio.Load` también lo encuentran en la próxima partida. Si el juego ya trae un
archivo con el mismo nombre, vale el del juego. Una respuesta de error no borra el
archivo anterior.

## Límites

- Solo direcciones `https://`, también cuando el sitio redirige (hasta 5 veces).
- Cada pedido espera hasta 30 segundos y recibe hasta 16 MB.
- Hasta 8 pedidos corren al mismo tiempo; los demás esperan su turno.
- Las cookies no se guardan. Salir del juego cancela todo.

## Dónde funciona

| Dónde | Cómo |
|---|---|
| Windows, macOS, Linux y Termux | usa el programa `curl` del sistema, que Windows 10 y macOS ya traen |
| Android | en el IDE y en los juegos generados. Solo los juegos que usan `http` piden el permiso de internet |
| Navegador | solo con sitios que permiten el acceso de otras páginas (CORS); si no, `error` avisa |

## Cuidado con las claves

Quien recibe el juego puede leer todo lo que hay en él, incluso contraseñas y
claves de acceso escritas en el código. No pongas en el juego una clave que no
pueda ser pública: guárdala en un servidor tuyo, y haz que el juego hable con él.
