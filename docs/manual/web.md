# Navegador

<!-- arte: web 7 -->

O interpretador também é compilado para WebAssembly. Com ele, o build gera uma
**página HTML única** com o jogo dentro:

```sh
mindstone build jogo.ss --name "Meu Jogo" --runtime mindstone-web.html
```

O `jogo.html` abre com dois cliques, sem servidor, e pode ser hospedado no
GitHub Pages, no itch.io (tipo "HTML") ou em qualquer site.

O [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) está em [Instalação](instalacao.md#baixar). Aberto sem jogo,
ele pede scripts `.ss` do disco e os roda.

## Diferenças

| Assunto | No navegador |
|---|---|
| Tela | um `<canvas>` com a mesma fonte da janela |
| Esc | chega ao script, não fecha o jogo |
| [storage](dados.md) | fica no IndexedDB; some se o usuário limpar os dados do site |
| [som](som.md) | começa depois do primeiro clique, toque ou tecla |
| `loc.Leave()` | mostra "Fim de jogo" e um botão para recomeçar |
| [rede](rede.md) | só com sites que permitem o acesso de outras páginas |
| `sys.os` | `"Web"` |
| teclado do celular | abre ao tocar num [campo de texto](interface.md#listas-abas-e-campos) |

## Um site inteiro em StoneScript

Este manual é um. As peças:

- [`config.fit`](configuracao.md#ocupar-a-tela-toda) ajusta a grade à página;
- [`web.path`](configuracao.md#web) dá um endereço a cada tela e faz o botão
  Voltar funcionar;
- [`web.language`](configuracao.md#web) diz em que idioma abrir;
- [`web.Open` e `web.Copy`](configuracao.md#web) abrem links e copiam texto;
- a [`ui`](interface.md) faz menus, busca e rolagem;
- o pacote [`markdown`](markdown.md) mostra os textos.

> [!NOTE]
> Leitores de tela e buscadores não leem o que está num canvas. Por isso este
> manual também existe como
> [Markdown no GitHub](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## iPhone e iPad

Hospede a página em `https`, abra no Safari e use Compartilhar → **Adicionar à
Tela de Início**. O jogo ganha ícone e abre em tela cheia.

## Compilar o runtime

Com o [Emscripten](https://emscripten.org) instalado:

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
```

Sai `build-web/mindstone-web.html`.
