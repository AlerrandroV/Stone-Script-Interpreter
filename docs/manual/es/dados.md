# Guardar datos

<!-- arte: dados 7 -->

`storage` guarda valores entre una partida y otra:

```stonescript rodar 40x4
var visitas = 0
?loc.begin
  visitas = storage.Incr("visitas")
>`1,1,Este ejemplo se abrió @visitas@ vez/veces
```

(En los ejemplos de este manual, el storage dura solo mientras la página está
abierta.)

| Función | Hace |
|---|---|
| `storage.Set(clave, valor)` | guarda |
| `storage.Get(clave)` | lee, o devuelve `null` |
| `storage.Get(clave, defecto)` | lee, o devuelve el valor por defecto |
| `storage.Has(clave)` | dice si existe |
| `storage.Incr(clave)` | suma 1 a un entero, lo guarda y lo devuelve |
| `storage.Incr(clave, n)` | suma `n` |
| `storage.Delete(clave)` | borra |
| `storage.Keys()` | lista las claves |

Guarda solo números, textos, booleanos y `null`. Cada script tiene su propio
espacio: un archivo importado no ve las claves del otro.

## Guardar listas y objetos

Junta los elementos en un texto, o usa el paquete `json`:

```sh
mindstone pkg install json
```

```stonescript trecho
var json = lua.Import("json")
storage.Set("mapa", json.encode([1, 2, 3]))
var mapa = json.decode(storage.Get("mapa", "[]"))
```

## Dónde se guarda

| Dónde se ejecuta | Carpeta |
|---|---|
| Linux y macOS | `~/.local/share/mindstone/` |
| Windows | `%LOCALAPPDATA%\mindstone\` |
| Juego generado con `build` | `games/NOMBRE/` dentro de la carpeta de arriba |
| Android | área privada de la app, separada por proyecto |
| Navegador | IndexedDB del sitio |

`--storage CARPETA` elige otra carpeta, y `--no-storage` lo guarda solo en
memoria.
