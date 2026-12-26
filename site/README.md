# Site do manual

A interface inteira é StoneScript, desenhada pelo `mindstone` compilado para
WebAssembly.

| Caminho | Conteúdo |
|---|---|
| `main.ss` | menu, busca, páginas e navegação |
| `arte/*.ss` | as animações, uma por arquivo; também rodam sozinhas |
| `packages.cfg` | os pacotes usados (o leitor de Markdown) |
| `../docs/manual/*.md` | os textos |

Para rodar no terminal ou, com `--window`, numa janela:

```sh
mindstone pkg --index ../registry/index.txt install
mindstone -I ../docs -I ../examples main.ss
```

Para gerar a página, com o runtime web (`mindstone-web.html`):

```sh
mindstone build main.ss --name MindStone --runtime mindstone-web.html \
  -I ../docs -I ../examples --add manual --add arte --add snake.ss --add hello.ss --add ilha.ss \
  -o index.html
```

O workflow `.github/workflows/site.yml` faz isso, testa a página no Chromium e a
publica no GitHub Pages a cada push na `main`.
