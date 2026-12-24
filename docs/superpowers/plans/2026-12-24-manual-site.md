# Manual e site: plano de implementação

**Goal:** publicar o manual do MindStone num site feito em StoneScript.

**Architecture:** o núcleo C++ ganha `ui`, `file` e `web`; um pacote
StoneScript transforma Markdown em componentes `ui`; `site/main.ss` junta os
dois e lê `docs/manual/*.md`, empacotados por `mindstone build` numa página.

**Tech Stack:** C++17, StoneScript, Emscripten, Playwright, GitHub Pages.

**Spec:** `docs/superpowers/specs/2026-12-24-manual-site-design.md`

## Global Constraints

- Sem dependências novas no núcleo; compila com GCC, Clang, MSVC e Emscripten.
- Nomes da `ui` do jogo são mantidos; toda extensão é marcada como nossa.
- Versão publicada de pacote não muda; o SHA-256 do índice confere.

## Review Focus

- Script do palco com erro ou com laço de palcos: não derruba a página.
- Texto com `[`, `#`, `\n` e `@` no Markdown: aparece como foi escrito.
- Janela muito estreita (40 colunas): nada fica inalcançável.
- Link para página ou seção que não existe: mensagem clara, sem travar.
- Componente removido dentro do próprio callback: sem uso de memória liberada.

## Tarefas

- [ ] 1. `ui`: `include/stone/ui.hpp`, `src/ui.cpp`, `tests/test_ui.cpp`
- [ ] 2. `file`, `web`, `config.fit`/`zoom`, `build --add`; terminal, janela e web
- [ ] 3. `registry/markdown/1.0.0/main.ss` e `tests/test_markdown.cpp`
- [ ] 4. `site/main.ss` e `site/arte/*.ss`
- [ ] 5. `docs/manual/*.md` e `tests/test_docs.cpp` (cobertura e links)
- [ ] 6. `.github/workflows/site.yml`, teste no Chromium, `CLAUDE.md`, README, SPEC
