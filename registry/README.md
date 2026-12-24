# Índice de pacotes do mindstone

Este é o índice que `mindstone pkg` usa por padrão. O arquivo
[`index.txt`](index.txt) lista os pacotes, e cada pasta guarda os arquivos de
uma versão (`nome/versão/`).

## Publicar um pacote

1. Escreva o pacote: um `main.ss` (o que `import nome` carrega) e, se
   quiser, outros arquivos, que o script carrega com `import nome/arquivo`.
   Dentro do pacote, `import outro` acha os pacotes de que ele depende.
   Um pacote em Lua tem um `init.lua` no lugar do `main.ss` e é carregado
   com `lua.Import("nome")`; os outros arquivos dele são
   `require("nome.arquivo")`.
2. Abra um pull request que:
   - cria a pasta `registry/nome/1.0.0/` com os arquivos;
   - acrescenta ao `index.txt` uma seção como esta:

     ```
     [nome 1.0.0]
     description = O que o pacote faz, numa linha
     license = MIT
     author = seu nome ou usuário
     depends = texto
     file = main.ss nome/1.0.0/main.ss SHA256_DO_ARQUIVO
     ```

   O SHA-256 sai de `sha256sum registry/nome/1.0.0/main.ss` (no Windows,
   `certutil -hashfile ARQUIVO SHA256`).
3. O CI instala todos os pacotes do índice e falha se algum hash não
   conferir.

Regras:

- Nome em minúsculas, com dígitos, `_` ou `-`, começando por letra.
- **Uma versão publicada não muda.** Para corrigir algo, crie
  `nome/1.0.1/` e uma seção nova; o SHA-256 impede que a versão antiga mude
  para quem já usa.
- Só código StoneScript, com licença que permita o uso: nada de código ou
  arte copiados de jogos.

## Pacotes fora deste repositório

Um pacote pode ficar no seu próprio repositório. Em vez de copiar os
arquivos para cá, a seção do índice aponta para eles com endereços completos:

```
[meupacote 2.0.0]
description = ...
archive = https://github.com/USUARIO/REPO/archive/refs/tags/v2.0.0.zip SHA256_DO_ZIP
path = src
```

`archive` é um ZIP (a pasta do topo que o GitHub cria é descartada) e `path`,
opcional, diz qual pasta do ZIP é o pacote. Também é possível listar
arquivos soltos com `file = CAMINHO URL SHA256`. Prefira o ZIP de uma
*release*, em que você mesmo envia o arquivo: assim o SHA-256 não muda.

## Seu próprio índice

Qualquer arquivo no mesmo formato serve de índice, por exemplo para pacotes
de uma escola ou de uma equipe:

```sh
mindstone pkg --index https://exemplo.com/index.txt search
MINDSTONE_INDEX=/pasta/index.txt mindstone pkg install algo
```

O formato completo está na seção 15.12 de [`docs/SPEC.md`](../docs/SPEC.md).
