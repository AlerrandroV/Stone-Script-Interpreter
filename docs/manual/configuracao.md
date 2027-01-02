# Configuração e sistema

## config

Defina no topo do script. A mudança vale a partir do frame seguinte.

| Propriedade | Padrão | Valores |
|---|---|---|
| `config.width` | 80 | 10 a 400 colunas |
| `config.height` | 24 | 5 a 200 linhas |
| `config.fps` | 30 | 1 a 240 |
| `config.title` | nome do arquivo | o título da janela |
| `config.background` | `""` | uma cor, ou `""` para o fundo padrão |
| `config.border` | `true` | a moldura em volta da tela |
| `config.orientation` | `horizontal` | `horizontal` ou `vertical`; usada no Android |
| `config.fit` | `false` | a grade ocupa a tela toda |
| `config.zoom` | 1 | 1 a 4; aumenta as letras com `config.fit` |

Um valor fora da faixa é erro.

### Ocupar a tela toda

Com `config.fit = true`, `width` e `height` seguem o tamanho do terminal, da
janela ou da página, e mudam quando ela muda. Leia `screen.w` e `screen.h` e
monte a tela na medida:

```stonescript trecho
config.fit = true
>`@screen.w - 6@,@screen.h - 1@,canto
```

É o modo certo para programas com menus e texto, como este manual. O app
Android ainda não o implementa: lá valem `width` e `height`.

## screen

| Nome | Valor |
|---|---|
| `screen.w`, `screen.h` | o tamanho atual, em células |
| `screen.i`, `screen.x` | sempre `0`; existem para scripts do Stone Story |

## sys

| Nome | Valor |
|---|---|
| `sys.os` | `"Linux"`, `"macOS"`, `"Windows"`, `"Android"` ou `"Web"` |
| `sys.args` | os [argumentos](ferramentas.md#argumentos) do script, uma lista de textos |
| `sys.isMobile`, `sys.isPC` | celular ou computador |
| `sys.fileUrl` | sempre `"local"` |
| `sys.Copy(texto)` | copia para a área de transferência; `false` se não há uma. No terminal, depende do programa de terminal |
| `sys.ReadLine(pergunta)` | espera uma linha digitada, em [programas sem tela](ferramentas.md#ler-o-que-se-digita); `null` se não há mais |

## web

Funciona só no [navegador](web.md). Nos outros sistemas, `web.available` é
`false`, e as funções devolvem `false` sem fazer nada.

| Nome | Faz |
|---|---|
| `web.available` | `true` no navegador |
| `web.path` | o que vem depois do `#` no endereço; atribuir muda o endereço |
| `web.language` | o idioma do navegador, como `"pt-BR"` ou `"ru"`; `""` fora dele |
| `web.Open(url)` | abre um link `http`, `https` ou `mailto` em outra aba |
| `web.Copy(texto)` | copia para a área de transferência |

`web.path` dá a cada tela o próprio endereço, e o botão Voltar funciona: quando
o usuário volta, `web.path` muda, e o script mostra a tela certa.

```stonescript rodar 40x4
?web.available
  >`1,1,Você está em @web.path@
:
  >`1,1,Fora do navegador (@sys.os@)
```
