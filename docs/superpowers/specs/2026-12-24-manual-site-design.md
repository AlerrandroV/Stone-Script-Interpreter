# Manual do MindStone: design

Aprovado em 2026-12-24.

## Intenção

Um manual completo e profissional do projeto, dividido por tópicos, num site
cuja interface inteira é StoneScript rodando no navegador (WebAssembly). O site
ensina a linguagem e, ao mesmo tempo, prova o que ela consegue fazer.

## Objetivos

- `ui` nativa, compatível com a base da `ui` do Stone Story, com extensões:
  rolagem, listas, abas, campo de texto, tabelas e um palco que roda outro
  script.
- Pacote `markdown`, escrito em StoneScript e instalável com `mindstone pkg`.
- Site: menu, busca, links diretos, voltar e avançar do navegador, exemplos que
  rodam na página, layout de celular, animações em ASCII com opção de desligar.
- Conteúdo em português em `docs/manual/*.md`, legível também no GitHub.
- O manual acompanha o código: um teste falha se uma função nativa não estiver
  no manual ou se houver link quebrado. A regra fica no `CLAUDE.md`.
- Publicação no GitHub Pages a cada push na `main`.

## Fora do escopo

- Editor de código no site; tradução do manual.
- Leitores de tela e buscadores: o site é desenhado num canvas. A versão
  acessível é o Markdown no GitHub.

## Abordagens consideradas

1. **Seguir a `ui` do Stone Story e estendê-la** (escolhida): scripts do jogo
   podem funcionar aqui, e uma pendência do projeto é resolvida.
2. API própria: liberdade total, mas incompatível com o jogo.

## Decisões de implementação (nossas)

- `file.Read`/`file.Exists`: leitura de textos nas mesmas pastas do `import`,
  sem caminho absoluto nem `..`. `mindstone build --add` os leva no jogo.
- `web.Open`, `web.Copy`, `web.path`: só agem no navegador.
- `config.fit` e `config.zoom`: a grade acompanha o tamanho da janela.
- O sumário é `docs/manual/README.md`: o GitHub o mostra e o site o usa de menu.
- Ilustrações: um comentário `<!-- arte: nome -->` no Markdown, invisível no
  GitHub, vira o script `site/arte/nome.ss` no site.
