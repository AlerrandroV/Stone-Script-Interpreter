# Como contribuir

<!-- arte: contribuir 7 -->

Relatos de erro, correções no manual, pacotes e código são bem-vindos em
[github.com/AlerrandroV/Stone-Script-Interpreter](https://github.com/AlerrandroV/Stone-Script-Interpreter).

## Preparar o ambiente

No Linux, instale antes os cabeçalhos da janela:

```sh
sudo apt install cmake g++ libreadline-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev \
  libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev \
  wayland-protocols libegl1-mesa-dev libgles2-mesa-dev libdrm-dev \
  libgbm-dev libudev-dev libdbus-1-dev libdecor-0-dev
```

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Sem a janela, `-DMINDSTONE_WINDOW=OFF` dispensa os cabeçalhos.

## Testes

Cada `tests/test_*.cpp` é um programa simples com `CHECK` e `CHECK_EQ`. O CI
roda todos no Linux, macOS e Windows, com sanitizers e em outras arquiteturas.

Um erro corrigido ganha um teste que falhava antes da correção.

Antes de enviar uma mudança, rode `tools/check.sh`: ele compila, roda os testes,
procura defeitos no C++ com o `clang-tidy` 18 e, se houver Android SDK, confere
o app. Para uma parte só, use `tools/check.sh core`, `tidy` ou `android`.

## O manual muda junto com o código

As páginas ficam em `docs/manual/`. Toda mudança no código que altere o que o
usuário vê atualiza o manual **no mesmo commit**. O teste `docs` ajuda e falha
quando:

- uma função nativa, um componente ou uma opção não aparece no manual;
- um link ou uma âncora não existe;
- um exemplo não compila, ou um exemplo `rodar` dá erro;
- uma página não está no sumário (`docs/manual/README.md`);
- uma tradução não tem as mesmas páginas, ou uma página não tem os mesmos
  títulos, exemplos, tabelas e links.

Os testes `site_*` abrem todas as páginas no site, em todos os idiomas, em tela
larga e de celular, e rodam as animações.

### Escrever uma página

É Markdown comum, que também se lê no GitHub. O site entende mais três coisas:

| No arquivo | No site |
|---|---|
| ` ```stonescript rodar 40x8 ` | o exemplo roda logo abaixo, em 40 colunas por 8 linhas |
| `<!-- arte: nome 7 -->` | a animação `site/arte/nome.ss`, com 7 linhas |
| `<!-- jogo: snake 40x20 -->` | o jogo `examples/snake.ss` |

Um trecho que não roda sozinho, porque importa um arquivo que o leitor não
tem, usa ` ```stonescript trecho `. Sua sintaxe ainda é conferida.

### Traduções

O manual é escrito em português, em `docs/manual/`, e traduzido nas pastas `en`,
`es` e `ru`, com os mesmos nomes de arquivo. Uma mudança numa página é feita nas
quatro. Os textos do próprio site, e as palavras dentro das animações, estão em
`site/textos.ss`.

O código dos exemplos também é traduzido, menos o que se escreve como está:
`rodar`, `trecho` e os nomes de funções e arquivos.

### Ver o site

```sh
cd site
mindstone pkg --index ../registry/index.txt install
mindstone --window -I ../docs -I ../examples main.ss
```

O site é publicado sozinho a cada push na `main`.

## Publicar uma versão

Mude o número em `project(mindstone VERSION …)`, no `CMakeLists.txt`, e nos dois
arquivos que ele cita. Quando a mudança chega à `main` e todos os testes passam,
o workflow `release.yml` cria sozinho a tag e o
[Release](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases), com os
binários, o APK assinado e a página web.

Para conferir antes, sem publicar nada:

```sh
GH_REPO=AlerrandroV/Stone-Script-Interpreter tools/release.sh COMMIT --dry-run
```
