# First game

In five steps you will make a game where a basket catches falling stones.

<!-- arte: frames 7 -->

## 1. Text on the screen

Create the file `stones.ss`:

```stonescript rodar 40x5
>`2,1,#yellow,Hello, stone!
>`2,3,Frame @time@
```

Run it with `mindstone stones.ss`. Esc leaves.

The whole script runs **again every frame**, 30 times per second. The line that
starts with `>` writes on the screen, in the form `` >`column,line,#color,text ``.
What is between `@` is worked out at that moment, and `time` counts the frames.

## 2. Something that moves

```stonescript rodar 40x5
var x = 0
x = x + 1
?x > 39
  x = 0
>`@x@,2,#cyan,●
```

`var x = 0` counts **only the first time**. In the other frames the line does
nothing, and `x` keeps the value it had. The `?` opens a condition, and the
indented lines run when it is true.

## 3. The player

```stonescript rodar 40x5
var basket = 18
?keyboard.Down(left)
  basket--
?keyboard.Down(right)
  basket++
basket = math.Clamp(basket, 0, 35)
>`@basket@,3,#ffd75f,\___/
>`1,0,#gray,Click here and use the arrows
```

`math.Clamp` keeps the basket from leaving the screen.

## 4. The complete game

```stonescript rodar 40x14
config.title = "Stones"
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

// The stone falls one line every 4 frames.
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

>`1,0,#a8e08a,Score @score@   Best @best@
>`@px@,@py@,#d7afff,●
>`@basket@,12,#ffd75f,\___/
```

What is new:

- `func` creates a [function](funcoes.md);
- `rng` is a random number from 0 to 9999, and `%` is the remainder of a division;
- `:` is the "else" of the condition;
- `storage` [saves data](dados.md) between one game and the next;
- `config` sets the [title and size](configuracao.md) of the screen.

## 5. Send it to a friend

```sh
mindstone build stones.ss --name "Stones"
```

Out comes an executable with the game inside. Whoever gets it does not need to
install anything. You can also build an Android app or a web page:
[Building an executable](distribuir.md).

> [!TIP]
> Change something and see what happens: two stones, a speed that grows with
> the score, three lives.
