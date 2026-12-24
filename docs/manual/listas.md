# Listas

Uma lista (array) guarda vários valores em ordem. A primeira posição é 0:

```stonescript rodar 40x5
var itens = [espada, escudo]
?loc.begin
  itens.Add("poção")
>`1,1,Primeiro: @itens[0]@
>`1,2,São @itens.Count()@: @itens@
```

Uma lista pode misturar tipos e conter outras listas: `[[1, 2], [3, 4]]`. A
declaração pode ocupar várias linhas dentro dos colchetes.

## Funções

| Uso | Faz |
|---|---|
| `a[i]` | lê a posição `i`; fora da lista é erro |
| `a[i] = v` ou `a.Emplace(i, v)` | troca o valor |
| `a.Add(v)` | acrescenta no fim |
| `a.Insert(i, v)` | insere na posição `i` |
| `a.RemoveAt(i)` | tira e devolve o valor |
| `a.Clear()` | esvazia |
| `a.Count()` | quantos itens há |
| `a.Contains(v)` | `true` se `v` está na lista |
| `a.IndexOf(v)` | a posição de `v`, ou `-1` |
| `a.Sort()` | ordena do menor para o maior |

`Contains` e `IndexOf` comparam exato, ao contrário do `=` entre textos.

## Um bando de coisas

O uso mais comum em jogos é uma lista de objetos simples, cada um uma lista
`[x, y, velocidade]`:

```stonescript rodar 40x8
var gotas = []
?loc.begin
  for i = 1..20
    gotas.Add([rng % 40, rng % 8, 1 + rng % 3])
for g : gotas
  ?time % (5 - g[2]) = 0
    g[1] = (g[1] + 1) % 8
  >`@g[0]@,@g[1]@,#7fd7ff,|
```

## Remover enquanto percorre

Vá do fim para o começo, assim as posições que faltam não mudam:

```stonescript
var tiros = [3, 50, 12]
?tiros.Count() > 0
  for i = tiros.Count() - 1 .. 0
    ?tiros[i] > 40
      tiros.RemoveAt(i)
```

## Referências

`b = a` não copia a lista: as duas são a mesma. Para copiar, crie outra e
acrescente os itens um a um.
