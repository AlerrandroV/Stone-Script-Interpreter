# Condições

<!-- arte: decisao 7 -->

`?` testa uma condição. As linhas com mais recuo rodam se ela for verdadeira:

```stonescript rodar 40x4
var vida
vida = 100 - time % 100
?vida > 50
  >`1,1,#a8e08a,Tudo bem: @vida@
:?vida > 20
  >`1,1,#ffd75f,Cuidado: @vida@
:
  >`1,1,#red,Perigo: @vida@
```

| Forma | Lê-se |
|---|---|
| `?a` | se `a` |
| `:?b` | senão, se `b` |
| `:` | senão |

`:?` e `:` ficam no mesmo recuo do `?`.

## Juntar condições

```stonescript rodar 40x4
var x
x = time / 3 % 40
?x > 10 & x < 30
  >`1,2,#a8e08a,dentro
?x <= 10 | x >= 30
  >`1,2,#ff875f,fora
>`@x@,1,●
```

`&` é "e", `|` é "ou" e `!` na frente nega: `?!vivo`.

## Recuo

O recuo define o bloco. Use sempre a mesma quantidade de espaços por nível
(dois é o costume). Tabs também valem, mas não misture os dois.

## Linhas longas

Uma linha que começa com `^` continua a anterior:

```stonescript
var x = 5
?x > 1 &
^ x < 10 &
^ x ! 7
  >valeu
```

## Comentários

```stonescript
// até o fim da linha
/* ou em bloco,
   por várias linhas */
```
