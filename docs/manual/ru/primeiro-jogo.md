# Первая игра

За пять шагов вы сделаете игру, в которой корзина ловит падающие камни.

<!-- arte: frames 7 -->

## 1. Текст на экране

Создайте файл `stones.ss`:

```stonescript rodar 40x5
>`2,1,#yellow,Привет, камень!
>`2,3,Кадр @time@
```

Запустите его: `mindstone stones.ss`. Esc — выход.

Весь скрипт выполняется **заново в каждом кадре**, 30 раз в секунду. Строка,
которая начинается с `>`, пишет на экран, её вид —
`` >`столбец,строка,#цвет,текст ``. То, что стоит между `@`, вычисляется в этот
момент, а `time` считает кадры.

## 2. Что-то движется

```stonescript rodar 40x5
var x = 0
x = x + 1
?x > 39
  x = 0
>`@x@,2,#cyan,●
```

`var x = 0` действует **только в первый раз**. В остальных кадрах строка ничего не
делает, и `x` сохраняет своё значение. Знак `?` открывает условие, а строки с
отступом выполняются, когда оно истинно.

## 3. Игрок

```stonescript rodar 40x5
var basket = 18
?keyboard.Down(left)
  basket--
?keyboard.Down(right)
  basket++
basket = math.Clamp(basket, 0, 35)
>`@basket@,3,#ffd75f,\___/
>`1,0,#gray,Щёлкните сюда и жмите стрелки
```

`math.Clamp` не даёт корзине уйти за край экрана.

## 4. Игра целиком

```stonescript rodar 40x14
config.title = "Камни"
config.width = 40
config.height = 14

var basket = 18
var px = 20
var py = 0
var score = 0
var best = storage.Get("best", 0)

func NewStone()
  px = 1 + rng % 38
  py = 0

?keyboard.Down(left)
  basket--
?keyboard.Down(right)
  basket++
basket = math.Clamp(basket, 0, 35)

// Камень падает на одну строку каждые 4 кадра.
?time % 4 = 0
  py++
?py = 12
  ?px >= basket & px < basket + 5
    score++
    ?score > best
      best = score
      storage.Set("best", best)
  :
    score = 0
  NewStone()

>`1,0,#a8e08a,Очки @score@   Рекорд @best@
>`@px@,@py@,#d7afff,●
>`@basket@,12,#ffd75f,\___/
```

Что здесь нового:

- `func` создаёт [функцию](funcoes.md);
- `rng` — случайное число от 0 до 9999, а `%` — остаток от деления;
- `:` — это «иначе» в условии;
- `storage` [сохраняет данные](dados.md) между играми;
- `config` задаёт [заголовок и размер](configuracao.md) экрана.

## 5. Отправьте другу

```sh
mindstone build stones.ss --name "Камни"
```

Получится программа, внутри которой лежит игра. Тому, кто её получит, ничего
устанавливать не нужно. Ещё можно собрать приложение для Android или веб-страницу:
[Сборка программы](distribuir.md).

> [!TIP]
> Измените что-нибудь и посмотрите, что будет: два камня, скорость, которая растёт
> вместе с очками, три жизни.
