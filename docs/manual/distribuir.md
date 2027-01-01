# Gerar um executável

<!-- arte: distribuir 7 -->

```sh
mindstone build jogo.ss --name "Meu Jogo" -o MeuJogo
```

Sai um arquivo só, com o jogo dentro. Quem recebe abre e joga, sem instalar o
`mindstone`. O jogo abre numa janela, com teclado, mouse, toque e controle; com
`--terminal`, abre no terminal. Com `--text`, sai um programa
[sem tela](ferramentas.md#programas-sem-tela).

O build leva o script e tudo o que ele importa com `import`, `new`,
`lua.Import("…")` e `require("…")`, inclusive pacotes. Um erro de sintaxe
cancela o build.

## Arquivos de texto

Um arquivo citado com o caminho inteiro, como em
[`file.Read("creditos.txt")`](arquivos.md#ler-arquivos-de-texto), vai junto
sozinho. Se ele não existir, o build avisa.

Quando o caminho é montado com o jogo rodando, como
`file.Read("fases/" + n + ".txt")`, diga o que levar no arquivo `project.cfg`,
na pasta do projeto:

```
add = fases, creditos.txt
```

ou na linha de comando:

```sh
mindstone build jogo.ss --add fases --add creditos.txt
```

Uma pasta leva tudo o que há nela, menos arquivos ocultos. O caminho é o mesmo
que o script usa em `file.Read`.

## Sons

Os WAV citados em [`audio.Load("…")`](som.md#arquivos-wav) também vão sozinhos.

## Para outro sistema

Nada é compilado: o build copia um `mindstone` e anexa o jogo. Para gerar o
jogo de outro sistema, passe o `mindstone` dele, que se baixa em
[Instalação](instalacao.md#baixar):

| Destino | `--runtime` | Resultado |
|---|---|---|
| Linux | `bin/mindstone` de Linux | executável |
| Windows | `mindstone.exe` | `.exe` |
| macOS | `bin/mindstone` de macOS | `.app` |
| [Android](android.md) | `mindstone-android.apk` | `.apk` assinado |
| [Navegador](web.md) | `mindstone-web.html` | `.html` |

## macOS

O app não tem assinatura de desenvolvedor da Apple. Se o macOS recusar um app
baixado, use o botão direito → Abrir, ou:

```sh
xattr -dr com.apple.quarantine MeuJogo.app
```

Para distribuir sem esse aviso, assine e notarize com a sua conta da Apple.

## Dados do jogo

O [storage](dados.md#onde-fica) de cada jogo fica numa pasta com o nome dele.
Mudar o `--name` faz o jogo começar sem os dados antigos.
