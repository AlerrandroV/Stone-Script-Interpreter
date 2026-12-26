# Primer juego

En cinco pasos harás un juego en el que una cesta atrapa piedras que caen.

<!-- arte: frames 7 -->

## 1. Un texto en la pantalla

Crea el archivo `piedras.ss`:

```stonescript rodar 40x5
>`2,1,#yellow,¡Hola, piedra!
>`2,3,Frame @time@
```

Ejecútalo con `mindstone piedras.ss`. Esc sale.

El script entero se ejecuta **de nuevo en cada frame**, 30 veces por segundo. La
línea que empieza con `>` escribe en la pantalla, con la forma
`` >`columna,línea,#color,texto ``. Lo que va entre `@` se calcula en el momento,
y `time` cuenta los frames.

## 2. Algo que se mueve

```stonescript rodar 40x5
var x = 0
x = x + 1
?x > 39
  x = 0
>`@x@,2,#cyan,●
```

`var x = 0` vale **solo la primera vez**. En los demás frames la línea no hace
nada, y `x` conserva el valor que tenía. El `?` abre una condición, y las líneas
con sangría se ejecutan cuando es verdadera.

## 3. El jugador

```stonescript rodar 40x5
var cesta = 18
?keyboard.Down(left)
  cesta--
?keyboard.Down(right)
  cesta++
cesta = math.Clamp(cesta, 0, 35)
>`@cesta@,3,#ffd75f,\___/
>`1,0,#gray,Haz clic aquí y usa las flechas
```

`math.Clamp` impide que la cesta salga de la pantalla.

## 4. El juego completo

```stonescript rodar 40x14
config.title = "Piedras"
config.width = 40
config.height = 14

var cesta = 18
var px = 20
var py = 0
var puntos = 0
var record = storage.Get("record", 0)

func NuevaPiedra()
  px = 1 + rng % 38
  py = 0

?keyboard.Down(left)
  cesta--
?keyboard.Down(right)
  cesta++
cesta = math.Clamp(cesta, 0, 35)

// La piedra baja una línea cada 4 frames.
?time % 4 = 0
  py++
?py = 12
  ?px >= cesta & px < cesta + 5
    puntos++
    ?puntos > record
      record = puntos
      storage.Set("record", record)
  :
    puntos = 0
  NuevaPiedra()

>`1,0,#a8e08a,Puntos @puntos@   Récord @record@
>`@px@,@py@,#d7afff,●
>`@cesta@,12,#ffd75f,\___/
```

Lo que hay de nuevo:

- `func` crea una [función](funcoes.md);
- `rng` es un número al azar de 0 a 9999, y `%` es el resto de la división;
- `:` es el "si no" de la condición;
- `storage` [guarda datos](dados.md) entre una partida y otra;
- `config` define el [título y el tamaño](configuracao.md) de la pantalla.

## 5. Mándalo a un amigo

```sh
mindstone build piedras.ss --name "Piedras"
```

Sale un ejecutable con el juego dentro. Quien lo recibe no necesita instalar
nada. También se puede generar una app de Android o una página web:
[Generar un ejecutable](distribuir.md).

> [!TIP]
> Cambia algo y mira qué pasa: dos piedras, una velocidad que crece con los
> puntos, tres vidas.
