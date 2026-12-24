# Teclado e controle

<!-- arte: teclado 7 -->

## Ações: key

`key` funciona como no jogo original: um texto com as ações ativas. Serve para
teclado e controle ao mesmo tempo.

| Ação | Teclado | Controle |
|---|---|---|
| `left` `right` `up` `down` | setas ou WASD | direcional ou analógico |
| `primary` | Enter ou Espaço | A / ✕ |
| `back` | X | B / ○ |
| `ability1` `ability2` | Q, E | X, Y / □, △ |
| `bumpL` `bumpR` | Z, C | L1, R1 |

```stonescript rodar 40x5
var x = 20
?key = left
  x--
?key = right
  x++
?key = primaryBegin
  x = 20
>`@x@,2,#ffd75f,@
>`1,0,#gray,key: @key@
```

`leftBegin` vale só no frame em que a tecla desceu, e `leftEnd` no frame em
que subiu.

## Teclas: keyboard

Para ler qualquer tecla (não existe no jogo original):

| Uso | Valor |
|---|---|
| `keyboard.Down(tecla)` | `true` enquanto está apertada |
| `keyboard.Pressed(tecla)` | só no frame em que desceu |
| `keyboard.Released(tecla)` | só no frame em que subiu |
| `keyboard.Held()` | lista das teclas apertadas |
| `keyboard.text` | o que foi digitado neste frame, com acentos |

```stonescript rodar 40x5
>`1,1,Apertadas: @keyboard.Held()@
var ultimo = ""
?string.Size(keyboard.text) > 0
  ultimo = keyboard.text
>`1,2,Último texto: @ultimo@
```

Nomes: `a` a `z`, `0` a `9`, `space`, `enter`, `tab`, `backspace`, `delete`,
`escape`, `up`, `down`, `left`, `right`, `shift`, `ctrl`, `alt`, `f1` a `f12`,
`home`, `end`, `pageup`, `pagedown`, `insert`, `numpad0` a `numpad9`, e a
pontuação: `minus`, `equals`, `comma`, `period`, `slash`, `semicolon`,
`apostrophe`, `grave`, `leftbracket`, `rightbracket`, `backslash`.

> [!NOTE]
> Esc fecha o jogo no terminal, na janela e no Android, e por isso não chega ao
> script. No navegador, chega.

### Soltar teclas no terminal

Terminais comuns não avisam quando uma tecla sobe. O `mindstone` recebe o
momento exato no kitty, WezTerm, foot, Ghostty e no Windows. Nos outros, ele é
estimado pela repetição da tecla. Na janela (`--window`) é sempre exato.

## Controles: gamepad

Até 4 controles, na janela, no Android e no navegador. O índice `i` vai de 0 a
3 e pode ser omitido.

| Uso | Valor |
|---|---|
| `gamepad.Down(botão, i)` | `true` enquanto está apertado |
| `gamepad.Pressed(botão, i)`, `gamepad.Released(botão, i)` | só no frame em que mudou |
| `gamepad.Held(i)` | lista dos botões apertados |
| `gamepad.lx`, `gamepad.ly`, `gamepad.rx`, `gamepad.ry` | analógicos, de -1 a 1; para baixo é positivo |
| `gamepad.l2`, `gamepad.r2` | gatilhos, de 0 a 1 |
| `gamepad.Axis(eixo, i)` | um eixo de qualquer controle |
| `gamepad.connected`, `gamepad.count` | se há controle, e quantos |
| `gamepad.name`, `gamepad.Name(i)`, `gamepad.IsConnected(i)` | nome e conexão |

Botões: `a` `b` `x` `y` (ou `cross` `circle` `square` `triangle`), `l1` `r1`
`l2` `r2` `l3` `r3`, `start` (`options`), `select` (`share`), `home` (`ps`) e
`up` `down` `left` `right`. O botão `home` sai do jogo, menos no navegador.
