# Visual e acessibilidade

Os valores ficam no código. Aqui está onde procurar e o que vale para todos.

| Onde | Fonte dos valores |
|---|---|
| App Android | `android/app/src/main/res/values/colors.xml`, `values-night/colors.xml` e `themes.xml` |
| Medidas e botões do app | `android/app/src/main/java/io/github/alerrandrov/mindstone/Ui.kt` |
| Site do manual | as cores no topo de `site/main.ss`; as animações em `site/arte/` |
| Componentes dos jogos | [`docs/manual/referencia-ui.md`](manual/referencia-ui.md) |
| Fonte da janela, do navegador e do Android | GNU Unifont, recortada por `tools/gen_font.py` |

## Regras

- O app usa Material 3, claro ou escuro como o sistema. No Android 12 ou mais
  novo, as cores vêm do papel de parede: use os atributos do tema, não cores fixas.
- Textos do app ficam em `strings.xml`. Quando o número pode ser 1, use `plurals`.
- Botão só com ícone tem `contentDescription`.
- O editor se usa inteiro com teclado físico, e o jogo também com controle e toque.
- O site e as animações são desenhados em caracteres. Confira em tela larga e de
  celular, nos quatro idiomas: os testes `site_*` abrem todas as páginas.
- Uma cor nunca é o único sinal de erro: há sempre um texto.

## Conferir

Os testes de interface do CI guardam telas do app nos três emuladores. Contraste,
leitor de tela e fonte grande não têm teste automático: confira à mão ao mudar uma
tela.
