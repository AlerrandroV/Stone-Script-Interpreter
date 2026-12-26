# Conditions

<!-- arte: decisao 7 -->

`?` tests a condition. The lines indented further run if it is true:

```stonescript rodar 40x4
var life
life = 100 - time % 100
?life > 50
  >`1,1,#a8e08a,All good: @life@
:?life > 20
  >`1,1,#ffd75f,Careful: @life@
:
  >`1,1,#red,Danger: @life@
```

| Form | Reads as |
|---|---|
| `?a` | if `a` |
| `:?b` | else, if `b` |
| `:` | else |

`:?` and `:` have the same indentation as the `?`.

## Joining conditions

```stonescript rodar 40x4
var x
x = time / 3 % 40
?x > 10 & x < 30
  >`1,2,#a8e08a,inside
?x <= 10 | x >= 30
  >`1,2,#ff875f,outside
>`@x@,1,●
```

`&` is "and", `|` is "or", and `!` in front negates: `?!alive`.

## Indentation

Indentation defines the block. Always use the same number of spaces per level
(two is the custom). Tabs work too, but do not mix them.

## Long lines

A line that starts with `^` continues the one before:

```stonescript
var x = 5
?x > 1 &
^ x < 10 &
^ x ! 7
  >it worked
```

## Comments

```stonescript
// to the end of the line
/* or a block,
   over several lines */
```
