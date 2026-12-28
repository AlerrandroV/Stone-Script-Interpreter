# Rede: desenho

Biblioteca nativa `http`, terceira parte das bibliotecas nativas. O desenho
geral foi aprovado em 24/12/2026: "nos jogos e no terminal". Este documento
fixa os detalhes.

## Por quê

Recordes online, novidades e fases baixadas em jogos feitos no celular; e, no
terminal do app, baixar arquivos para o projeto sem sair dele.

## O que entra

| Uso | Resultado |
|---|---|
| `http.Get(url[, cabecalhos])` | pede uma página |
| `http.Post(url, corpo[, cabecalhos])` | envia um texto, ou um valor como JSON |
| `http.Request(metodo, url[, corpo[, cabecalhos]])` | outro método: PUT, PATCH, DELETE, HEAD |
| `http.Download(url, nome[, cabecalhos])` | guarda a resposta na pasta de dados do jogo |
| `http.Encode(texto)` | prepara um texto para entrar num endereço |
| `http.available` | `false` onde não há rede |
| `json.Parse(texto)`, `json.Text(valor)`, `json.Object()` | lê, escreve e cria JSON |

Cabeçalhos são uma lista de pares: `["Accept", "text/plain"]`.

O pedido devolvido: `done`, `ok` (status 200 a 299), `status`, `text`, `error`,
`Header(nome)`, `Json()`, `Cancel()`. O jogo não para: `?r.done`.

Um objeto JSON: `dados.nome`, `Get(nome[, padrao])`, `Set`, `Has`, `Keys()`.

## Regras

- Só `https`, também nos redirecionamentos (até 5). Endereço ruim é erro de
  execução; falha de rede não é: aparece em `r.error`.
- 8 pedidos ao mesmo tempo, os outros esperam; 30 s cada; resposta até 16 MB.
- Cookies não são guardados. `User-Agent: mindstone`.
- Cabeçalhos com quebra de linha são recusados. Cabeçalhos e corpo não vão na
  linha de comando do `curl`, onde outros programas os veriam.
- `Download` usa a regra de nomes de `som.Save` e troca o arquivo só no fim.
- `file.Read` e `audio.Load` leem também o que foi baixado.
- Sair do jogo cancela tudo.

## Por sistema

| Onde | Como |
|---|---|
| Windows, macOS, Linux | o `curl` do sistema, numa thread; sem ele, `r.error` diz isso |
| Android | `HttpURLConnection` no player |
| Web | `fetch`; o navegador só libera sites que permitem (CORS) |
| Palco da `ui` | `http.available` é `false` |

A permissão de internet entra só nos jogos Android que usam `http` num script,
em StoneScript ou Lua; a tela Gerar jogo mostra isso.

## Terminal do app

`wget URL [-O ARQUIVO]` e `curl URL [-o ARQUIVO] [-X M] [-H C] [-d T] [-I]`,
como o `git`: comandos do app, com `^C` para cancelar.

## Não entra

WebSocket, servidor, cookies, `http` sem s, envio de arquivos por formulário.

## Caminhos considerados

| Caminho | A favor | Contra |
|---|---|---|
| **O que cada sistema já tem** (escolhido) | nada novo para baixar nem atualizar; certificados do sistema; jogos continuam pequenos | três implementações, com testes para cada uma |
| Uma biblioteca de rede e TLS no motor | uma implementação só | cerca de 1 MB a mais em cada jogo, e certificados e falhas de segurança por nossa conta |
| O jogo espera a resposta parado | código do jogo mais simples | a tela congela a cada pedido |

## Avisos no manual

Chaves escritas no jogo podem ser lidas por quem o recebe.
