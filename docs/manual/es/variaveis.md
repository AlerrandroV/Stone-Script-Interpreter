# Variables y tipos

<!-- arte: variaveis 7 -->

## Crear y cambiar

```stonescript rodar 40x4
var vida = 100
var nombre = "Ana"
vida = vida - 1
?vida = 0
  vida = 100
>`1,1,@nombre@ tiene @vida@ de vida
```

- `var x = valor` crea la variable. El valor inicial vale solo la primera vez
  ([por qué](frames.md#qué-se-conserva-entre-los-frames)).
- `var x` a secas empieza como `null`.
- `x = valor` la cambia, y `x++` y `x--` suman y restan 1.
- Los nombres llevan letras sin acento, números y `_`, y distinguen mayúsculas de
  minúsculas.

## Tipos

| Tipo | Ejemplo | `Type(x)` |
|---|---|---|
| entero (32 bits) | `42`, `-7` | `int` |
| número con decimales | `2.5` | `float` |
| texto | `"hola"` | `string` |
| booleano | `true`, `false` | `bool` |
| vacío | `null` | `null` |
| [lista](listas.md) | `[1, 2, 3]` | `array` |
| [función](funcoes.md) | `NuevaPiedra` | `function` |
| objeto | `import caixa`, `math` | `object` |

```stonescript rodar 40x4
>`1,1,@Type(3)@ @Type(3.5)@ @Type(hola)@ @Type([])@
```

## Palabras sueltas

Una palabra sin comillas que no es el nombre de nada **vale como texto**:

```stonescript rodar 40x3
var tono = azul
>`1,1,El color es @tono@
```

Es práctico (`keyboard.Down(left)`), pero esconde errores de escritura: `vdia` no
es un error, se convierte en el texto `"vdia"`. Si un valor aparece en la
pantalla con su propio nombre, revisa cómo está escrito.

> [!TIP]
> Si más tarde creas una variable llamada `azul`, el `azul` de arriba pasa a ser
> esa variable. En caso de duda, usa comillas.

Los colores como `#red` y `#ff8800` también son textos y no necesitan comillas.

## Verdadero o falso

Son falsos: `false`, `null`, `0`, `0.0` y el texto vacío `""`. Todo lo demás es
verdadero, incluso las listas vacías.

## Alcance

| Dónde nace | Dónde vale |
|---|---|
| en el archivo | en todo el archivo, mientras el juego se ejecuta |
| dentro de una función | solo en esa llamada |
| en el `for` | solo dentro del bucle |
| dentro de un `?` | igual que fuera de él: `?` no crea alcance |

Dentro de una función, `this.x` es siempre la variable `x` del archivo, aunque
haya un parámetro `x`.
