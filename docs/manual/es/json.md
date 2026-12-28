# JSON

JSON es un formato de texto para listas y objetos. Sirve para guardar el estado
de un juego, leer niveles escritos en archivos y hablar con otros programas.

```stonescript rodar 40x5
var texto = ascii
{"nombre": "Ana", "cosas": ["llave", "mapa"]}
asciiend
var jugador = json.Parse(texto)
>`1,1,@jugador.nombre@ tiene @jugador.cosas.Count()@ cosas
>`1,2,La primera es: @jugador.cosas[0]@
```

| Función | Hace |
|---|---|
| `json.Parse(texto)` | lee el texto y devuelve el valor |
| `json.Text(valor)` | escribe el valor como texto, en una línea |
| `json.Object()` | crea un objeto vacío |

Una lista de JSON se vuelve una lista, y un objeto de JSON se vuelve un objeto:

| Uso | Hace |
|---|---|
| `o.nombre` | lee; si no existe, el script se detiene con un error |
| `o.nombre = valor` | crea o cambia |
| `o.Get(nombre)`, `o.Get(nombre, defecto)` | lee; si no existe, devuelve `null` o el valor por defecto |
| `o.Set(nombre, valor)` | crea o cambia, con cualquier nombre |
| `o.Has(nombre)` | dice si existe |
| `o.Keys()` | lista los nombres, en orden |

Las mayúsculas y minúsculas importan en los nombres.

## Guardar listas y objetos

`storage` solo guarda valores simples. Con JSON, una lista o un objeto cabe en un
texto:

```stonescript rodar 40x4
var mapa = json.Parse(storage.Get("mapa", "[]"))
?loc.begin
  mapa.Add(time)
  storage.Set("mapa", json.Text(mapa))
>`1,1,Cosas guardadas: @mapa.Count()@
```

## Montar un objeto

```stonescript rodar 40x4
var record = json.Object()
record.nombre = "Ana"
record.puntos = 120
>`1,1,@json.Text(record)@
```

## Reglas

- Un texto que no es JSON detiene el script, y el error muestra la línea y la
  columna.
- Un entero demasiado grande para StoneScript se vuelve un número decimal.
- Las listas y los objetos llegan a 64 niveles, uno dentro de otro.
- `json.Text` escribe números, textos, booleanos, `null`, listas, objetos de JSON
  y tablas de [Lua](lua.md). Una tabla vacía de Lua sale como `[]`.

En Lua, usa `stone.json`. Un nombre que no está en el objeto da `nil`.
