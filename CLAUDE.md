# Instruções para o Claude neste repositório

## O manual muda junto com o código

As páginas de `docs/manual/*.md` são o manual do projeto e o conteúdo do site.
**Toda modificação no código-fonte que mude o que o usuário vê atualiza o
manual no mesmo commit**: função, opção, comportamento, limite ou mensagem.

- Função ou componente novo: descreva na página do assunto e em
  `funcoes-nativas.md` ou `referencia-ui.md`.
- Opção nova de linha de comando: `linha-de-comando.md`.
- Regra da linguagem: a página dela e `docs/SPEC.md`.
- Página nova: ponha no sumário, `docs/manual/README.md`.
- Mudou a estrutura do código: `arquitetura.md`.

O teste `docs` falha se faltar um nome, se um link quebrar ou se um exemplo der
erro. Ele não percebe um texto desatualizado: releia a página.

Os textos são em português. Ilustre os assuntos novos com uma animação em
`site/arte/` sempre que ajudar. O formato está em `docs/manual/contribuir.md`.

## Pacotes

Uma versão publicada em `registry/` não muda: crie outra versão e atualize o
SHA-256 em `registry/index.txt`.

## Conferir

```sh
cmake -S . -B build -DMINDSTONE_WINDOW=OFF
cmake --build build -j
ctest --test-dir build --output-on-failure
```
