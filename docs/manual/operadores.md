# Operadores

## Contas

| Operador | Faz | Exemplo |
|---|---|---|
| `+` | soma, ou junta textos | `2 + 3` é `5`; `"a" + 1` é `"a1"` |
| `-` | subtrai | `2 - 3` é `-1` |
| `*` | multiplica | `2 * 3` é `6` |
| `/` | divide | `7 / 2` é `3`; `7 / 2.0` é `3.5` |
| `%` | resto | `7 % 3` é `1` |

Entre dois inteiros, a divisão **arredonda para baixo**: `-5 / 2` é `-3`. Se
um dos lados tem vírgula, o resultado também tem. Dividir por zero é erro.

`+` junta da esquerda para a direita: `1 + 2 + " x"` é `"3 x"`, e
`"x " + 1 + 2` é `"x 12"`.

## Comparações

| Operador | Entre números | Entre textos |
|---|---|---|
| `=` | igual | o da esquerda **contém** o da direita |
| `!` | diferente | não contém |
| `<` `>` `<=` `>=` | ordem | ordem alfabética |

O `=` entre textos não diferencia maiúsculas e procura um dentro do outro:

```stonescript rodar 40x5
var lugar = "Caverna de Gelo"
?lugar = gelo
  >`1,1,#a8e08a,"gelo" está no nome
?!string.Equals(lugar, gelo)
  >`1,2,#d7afff,mas não é igual a "gelo"
```

Para igualdade exata, use `string.Equals(a, b)`.

> [!WARNING]
> Todo texto contém o texto vazio: `?nome = ""` é sempre verdadeiro. Para
> saber se um texto está vazio, use `?string.Size(nome) = 0`.

`=` no começo da linha é atribuição; em qualquer outro lugar é comparação.
Assim, `var cheio = vida = 100` guarda `true` ou `false`.

## Lógica

| Operador | Significa |
|---|---|
| `&` | e |
| `\|` | ou |
| `!` antes do valor | não |

O lado direito só é calculado se for preciso.

## Ordem

Da primeira conta a ser feita para a última:

1. `.` `[]` `()`
2. `!` e `-` na frente do valor
3. `*` `/` `%`
4. `+` `-`
5. `=` `!` `<` `>` `<=` `>=`
6. `&`
7. `|`

Parênteses mudam a ordem. `a < b < c` é erro: escreva `a < b & b < c`.
