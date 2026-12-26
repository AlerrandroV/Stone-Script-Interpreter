# Errors

<!-- arte: erros 7 -->

## Syntax errors

They are found before the script runs, with file, line and column:

```texto
game.ss:3:8: expected an expression
```

To only check, without running:

```sh
mindstone --check game.ss
```

## Runtime errors

They stop **the current frame** at the line of the error. The next frame runs
normally, so the game goes on, but what would come after that line does not
happen. The message appears on the last line of the screen, and the full list
comes out in the terminal when the game ends.

```stonescript rodar 50x4
var list = [1, 2]
>`1,1,this line appears
var x = list[7]
>`1,2,this one does not
```

## Common messages

Messages are in English.

| Message | Likely cause |
|---|---|
| `cannot call 'X' on the text "name"` | `name` does not exist and became [text](variaveis.md#bare-words): check the spelling or the `import` |
| `(is 'name' defined?)` | the same case |
| `division by zero` | the divisor is 0 in some frame |
| index outside the list | the list is empty or the loop went past the end |

## Debugging

- Show values on the screen with `>@value@`: simple prints pile up in the corner.
- Run a few frames without opening the screen, with simulated keys:

```sh
mindstone --frames 60 --press 10:down --press 30:primary game.ss
```

- `--seed 1` always repeats the same random numbers.
- Try pieces of code in the [console](console.md).
