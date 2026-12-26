# Клавиатура и геймпад

<!-- arte: teclado 7 -->

## Действия: key

`key` работает как в исходной игре: это строка с активными действиями. Она подходит
сразу для клавиатуры и геймпада.

| Действие | Клавиатура | Геймпад |
|---|---|---|
| `left` `right` `up` `down` | стрелки или WASD | крестовина или стик |
| `primary` | Enter или Пробел | A / ✕ |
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

`leftBegin` есть только в кадре, когда клавишу нажали, а `leftEnd` — когда её
отпустили.

## Клавиши: keyboard

Чтобы читать любую клавишу (в исходной игре этого нет):

| Запись | Значение |
|---|---|
| `keyboard.Down(key)` | `true`, пока клавиша нажата |
| `keyboard.Pressed(key)` | только в кадре, когда её нажали |
| `keyboard.Released(key)` | только в кадре, когда её отпустили |
| `keyboard.Held()` | список нажатых клавиш |
| `keyboard.text` | что напечатано в этом кадре, на любом языке |

```stonescript rodar 40x5
>`1,1,Нажаты: @keyboard.Held()@
var last = ""
?string.Size(keyboard.text) > 0
  last = keyboard.text
>`1,2,Последний текст: @last@
```

Имена: от `a` до `z`, от `0` до `9`, `space`, `enter`, `tab`, `backspace`,
`delete`, `escape`, `up`, `down`, `left`, `right`, `shift`, `ctrl`, `alt`, от `f1`
до `f12`, `home`, `end`, `pageup`, `pagedown`, `insert`, от `numpad0` до `numpad9`
и знаки: `minus`, `equals`, `comma`, `period`, `slash`, `semicolon`, `apostrophe`,
`grave`, `leftbracket`, `rightbracket`, `backslash`.

> [!NOTE]
> Esc закрывает игру в терминале, в окне и на Android, поэтому до скрипта не
> доходит. В браузере — доходит.

### Отпускание клавиш в терминале

Обычные терминалы не сообщают, что клавишу отпустили. В kitty, WezTerm, foot,
Ghostty и в Windows `mindstone` знает точный момент. В остальных он оценивается по
повтору клавиши. В окне (`--window`) он точен всегда.

## Геймпады: gamepad

До 4 геймпадов: в окне, на Android и в браузере. Номер `i` — от 0 до 3, его можно
не писать.

| Запись | Значение |
|---|---|
| `gamepad.Down(button, i)` | `true`, пока кнопка нажата |
| `gamepad.Pressed(button, i)`, `gamepad.Released(button, i)` | только в кадре, когда это изменилось |
| `gamepad.Held(i)` | список нажатых кнопок |
| `gamepad.lx`, `gamepad.ly`, `gamepad.rx`, `gamepad.ry` | стики, от -1 до 1; вниз — положительное |
| `gamepad.l2`, `gamepad.r2` | курки, от 0 до 1 |
| `gamepad.Axis(axis, i)` | одна ось любого геймпада |
| `gamepad.connected`, `gamepad.count` | есть ли геймпад и сколько их |
| `gamepad.name`, `gamepad.Name(i)`, `gamepad.IsConnected(i)` | название и подключение |

Кнопки: `a` `b` `x` `y` (или `cross` `circle` `square` `triangle`), `l1` `r1` `l2`
`r2` `l3` `r3`, `start` (`options`), `select` (`share`), `home` (`ps`) и `up`
`down` `left` `right`. Кнопка `home` выходит из игры, но не в браузере.
