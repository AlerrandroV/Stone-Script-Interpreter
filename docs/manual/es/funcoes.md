# Funciones

<!-- arte: funcoes 7 -->

```stonescript rodar 40x4
func Doble(n)
  return n * 2

>`1,1,El doble de 21 es @Doble(21)@
```

- `func` va en el nivel exterior del archivo, nunca dentro de otra función o de
  un `?`.
- Se puede llamar antes de la línea en la que aparece.
- `return` devuelve un valor. Sin él, la función devuelve `null`.
- Un argumento que falta vale `null`. Uno de más es un error.
- Las funciones pueden llamarse a sí mismas, hasta 215 niveles.

## Las variables de la función

Un `var` dentro de la función vuelve a empezar **en cada llamada**, a diferencia
del `var` del archivo:

```stonescript rodar 40x4
var total = 0

func Sumar(hasta)
  var suma = 0
  for i = 1..hasta
    suma = suma + i
  total = suma

Sumar(10)
>`1,1,1 + 2 + ... + 10 = @total@
```

La función ve y cambia las variables del archivo (`total`). Si un parámetro tiene
el mismo nombre, usa `this.total` para la del archivo.

## Funciones como valores

El nombre sin paréntesis es la propia función. Puedes guardarla, pasarla y
llamarla después:

```stonescript rodar 40x4
func Gritar(s)
  return string.ToUpper(s)
func Aplicar(f, valor)
  return f(valor)

>`1,1,@Aplicar(Gritar, "piedra")@
```

Así es como los [componentes](interface.md) avisan al script:
`boton.SetPressed(AlPulsar)`.

## Listas y objetos

Los números y los textos se copian al pasarlos a una función. Las listas y los
objetos no: si la función cambia la lista, quien la llamó ve el cambio.
