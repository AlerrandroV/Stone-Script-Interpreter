# JSON

JSON é um formato de texto para listas e objetos. Serve para guardar o estado de
um jogo, ler fases escritas em arquivos e conversar com outros programas.

```stonescript rodar 40x5
var texto = ascii
{"nome": "Ana", "itens": ["chave", "mapa"]}
asciiend
var jogador = json.Parse(texto)
>`1,1,@jogador.nome@ tem @jogador.itens.Count()@ itens
>`1,2,O primeiro é: @jogador.itens[0]@
```

| Função | Faz |
|---|---|
| `json.Parse(texto)` | lê o texto e devolve o valor |
| `json.Text(valor)` | escreve o valor como texto, numa linha |
| `json.Object()` | cria um objeto vazio |

Uma lista do JSON vira uma lista, e um objeto do JSON vira um objeto:

| Uso | Faz |
|---|---|
| `o.nome` | lê; se não existir, o script para com um erro |
| `o.nome = valor` | cria ou troca |
| `o.Get(nome)`, `o.Get(nome, padrão)` | lê; se não existir, devolve `null` ou o padrão |
| `o.Set(nome, valor)` | cria ou troca, com um nome qualquer |
| `o.Has(nome)` | diz se existe |
| `o.Keys()` | lista os nomes, na ordem |

Maiúsculas e minúsculas fazem diferença nos nomes.

## Guardar listas e objetos

`storage` só guarda valores simples. Com JSON, uma lista ou um objeto cabe num
texto:

```stonescript rodar 40x4
var mapa = json.Parse(storage.Get("mapa", "[]"))
?loc.begin
  mapa.Add(time)
  storage.Set("mapa", json.Text(mapa))
>`1,1,Itens guardados: @mapa.Count()@
```

## Montar um objeto

```stonescript rodar 40x4
var recorde = json.Object()
recorde.nome = "Ana"
recorde.pontos = 120
>`1,1,@json.Text(recorde)@
```

## Regras

- Um texto que não é JSON para o script, e o erro mostra a linha e a coluna.
- Um inteiro grande demais para o StoneScript vira um número decimal.
- São até 64 níveis de listas e objetos, um dentro do outro.
- `json.Text` escreve números, textos, booleanos, `null`, listas, objetos do JSON
  e tabelas do [Lua](lua.md). Uma tabela vazia do Lua sai como `[]`.

No Lua, use `stone.json`. Um nome que não existe no objeto dá `nil`.
