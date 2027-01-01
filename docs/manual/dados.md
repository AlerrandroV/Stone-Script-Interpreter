# Salvar dados

<!-- arte: dados 7 -->

`storage` guarda valores entre uma partida e outra:

```stonescript rodar 40x4
var visitas = 0
?loc.begin
  visitas = storage.Incr("visitas")
>`1,1,Este exemplo abriu @visitas@ vez(es)
```

(Nos exemplos deste manual, o storage dura só enquanto a página está aberta.)

| Função | Faz |
|---|---|
| `storage.Set(chave, valor)` | grava |
| `storage.Get(chave)` | lê, ou devolve `null` |
| `storage.Get(chave, padrão)` | lê, ou devolve o padrão |
| `storage.Has(chave)` | diz se existe |
| `storage.Incr(chave)` | soma 1 a um inteiro, grava e devolve |
| `storage.Incr(chave, n)` | soma `n` |
| `storage.Delete(chave)` | apaga |
| `storage.Keys()` | lista as chaves |

Só guarda números, textos, booleanos e `null`. Cada script tem o próprio
espaço: um arquivo importado não vê as chaves do outro.

Para textos grandes e arquivos, veja [Ferramentas e arquivos](ferramentas.md).

## Guardar listas e objetos

Junte os itens num texto com o [JSON](json.md):

```stonescript trecho
storage.Set("mapa", json.Text([1, 2, 3]))
var mapa = json.Parse(storage.Get("mapa", "[]"))
```

## Onde fica

| Onde roda | Pasta |
|---|---|
| Linux e macOS | `~/.local/share/mindstone/` |
| Windows | `%LOCALAPPDATA%\mindstone\` |
| Jogo gerado com `build` | `games/NOME/` dentro da pasta acima |
| Android | área privada do app, separada por projeto |
| Navegador | IndexedDB do site |

`--storage PASTA` escolhe outra pasta, e `--no-storage` guarda só em memória.
