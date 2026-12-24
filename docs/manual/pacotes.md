# Usar e publicar pacotes

<!-- arte: pacotes 6 -->

`mindstone pkg` instala bibliotecas de StoneScript e de Lua.

```sh
mindstone pkg search            # lista os pacotes
mindstone pkg install caixa     # instala caixa e o que ela usa
mindstone pkg list
```

```stonescript trecho
var caixa = import caixa
>`2,1,@caixa.Topo(20)@
>`2,2,@caixa.Meio("Pontos: 10", 20)@
>`2,3,@caixa.Base(20)@
```

Os pacotes vão para `packages/`, na pasta atual. O arquivo `packages.cfg`
guarda o que o projeto usa: quem baixar o projeto roda `mindstone pkg install`
e recebe os mesmos pacotes. Com `-g`, o pacote vale para todos os projetos.

## Pacotes do índice

| Pacote | Para quê |
|---|---|
| `texto` | repetir, preencher e centralizar texto |
| `caixa` | molduras de texto |
| `json` | converter valores em JSON (Lua) |
| [`markdown`](markdown.md) | mostrar Markdown com a `ui` |

## Publicar

1. Crie `registry/nome/1.0.0/` com um `main.ss` (ou um `init.lua`, para Lua).
2. Acrescente uma seção a `registry/index.txt`:

```texto
[nome 1.0.0]
description = O que o pacote faz, numa linha
license = MIT
author = seu nome
depends = texto
file = main.ss nome/1.0.0/main.ss SHA256_DO_ARQUIVO
```

3. Abra um pull request. O CI instala todos os pacotes e confere os hashes.

O SHA-256 sai de `sha256sum main.ss`. **Uma versão publicada não muda**: para
corrigir algo, crie uma versão nova.

Um pacote também pode ficar no seu repositório, com o índice apontando para um
ZIP. O formato completo está no
[registry/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/registry/README.md).

## Segurança

O índice e os downloads usam `https`, e cada arquivo é conferido pelo SHA-256
antes de ser instalado. Isso garante que o arquivo é o do índice, não que o
código seja bom: leia o que você instala.
