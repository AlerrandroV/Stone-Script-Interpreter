# Rede

<!-- arte: rede 7 -->

`http` pede páginas e envia dados pela internet: recordes online, novidades e
fases baixadas. O jogo não para enquanto espera a resposta.

```stonescript trecho
var pedido = null
?loc.begin
  pedido = http.Get("https://exemplo.com/novidades.txt")
?!pedido.done
  >`1,1,Carregando...
:?pedido.ok
  >`1,1,@pedido.text@
:
  >`1,1,Não deu: @pedido.status@ @pedido.error@
```

Peça uma vez só, em `?loc.begin` ou quando o jogador tocar em algo. Um pedido
fora de uma condição sairia de novo a cada quadro.

## Pedir

| Função | Faz |
|---|---|
| `http.Get(endereço)` | pede uma página |
| `http.Post(endereço, corpo)` | envia um texto, ou outro valor como [JSON](json.md) |
| `http.Request(método, endereço, corpo)` | usa outro método: `PUT`, `PATCH`, `DELETE` ou `HEAD`. O corpo é opcional |
| `http.Download(endereço, nome)` | guarda a resposta num arquivo |
| `http.Encode(texto)` | prepara um texto para entrar num endereço: `"a b"` vira `a%20b` |
| `http.available` | `false` onde não há rede, como nos exemplos deste manual |

Todas, menos `Encode`, aceitam cabeçalhos no fim: uma lista de nomes e valores,
como `["Accept", "text/plain"]`, ou um objeto do JSON.

## A resposta

| Uso | Valor |
|---|---|
| `pedido.done` | `true` quando terminou, bem ou mal |
| `pedido.ok` | `true` se o site respondeu com sucesso (status de 200 a 299) |
| `pedido.status` | o número da resposta, como 404; 0 se não houve resposta |
| `pedido.text` | o texto da resposta |
| `pedido.error` | o que deu errado na conexão, ou vazio |
| `pedido.Json()` | a resposta como [JSON](json.md); `null` se não for JSON, e `error` diz por quê |
| `pedido.Header(nome)` | um cabeçalho da resposta, ou `null` |
| `pedido.Cancel()` | desiste do pedido |

Falta de internet não para o jogo: aparece em `error`. Um endereço errado no
código para o script com um erro.

## Baixar arquivos

```stonescript trecho
?loc.begin
  http.Download("https://exemplo.com/fase2.txt", "fase2.txt")
?file.Exists("fase2.txt")
  var fase = file.Read("fase2.txt")
```

O arquivo fica junto dos [dados do jogo](dados.md), e `file.Read` e `audio.Load`
o encontram na próxima partida também. Se o jogo já vem com um arquivo de mesmo
nome, vale o do jogo. Uma resposta de erro não apaga o arquivo antigo.

## Limites

- Só endereços `https://`, também quando o site redireciona (até 5 vezes).
- Cada pedido espera até 30 segundos e recebe até 16 MB.
- Até 8 pedidos correm ao mesmo tempo; os outros esperam a vez.
- Cookies não são guardados. Sair do jogo cancela tudo.

## Onde funciona

| Onde | Como |
|---|---|
| Windows, macOS, Linux e Termux | usa o programa `curl` do sistema, que o Windows 10 e o macOS já trazem |
| Android | na IDE e nos jogos gerados. Só os jogos que usam `http` pedem a permissão de internet |
| Navegador | só com sites que permitem o acesso de outras páginas (CORS); senão, `error` avisa |

## Cuidado com chaves

Quem recebe o jogo consegue ler tudo o que está nele, inclusive senhas e chaves
de acesso escritas no código. Não ponha no jogo uma chave que não possa ser
pública: guarde-a num servidor seu, e faça o jogo falar com ele.
