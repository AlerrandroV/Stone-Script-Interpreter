# Criar jogos no celular

<!-- arte: ide 7 -->

O app MindStone faz um jogo do começo ao fim, sem PC: escrever, testar,
guardar versões, publicar no GitHub e gerar o APK. Funciona no Android 7.0 ou
mais novo.

## Projetos

Cada jogo é um **projeto**: uma pasta com os scripts, os arquivos e os pacotes
dele. A lista de projetos é a primeira tela, e os exemplos já vêm nela.
Depois de atualizar o app, **Exemplos**, no menu ⋮ da lista, cria um projeto
com a versão nova de cada um, sem mexer nos seus.

- **☰** abre a árvore de arquivos: criar, importar, renomear, mover, duplicar
  e apagar. Segure um arquivo para ver as opções.
- **▶** roda o arquivo principal, mesmo com outro aberto. Para trocar o
  principal, segure o arquivo em ☰ e escolha **Usar como principal**.
- **Rodar este arquivo**, no menu ⋮, roda a aba atual.

O editor colore o código, abre arquivos em abas e confere os erros enquanto
você digita: toque na barra de baixo para ir até o erro.

**Exportar .zip** guarda o projeto fora do app, e **Importar** aceita esse zip,
um feito no PC ou um script solto.

**Importar arquivo**, em ☰, traz arquivos do celular. Uma imagem pode virar um
script que a [desenha com caracteres](imagens.md): escolha o nome e a largura,
veja a prévia e toque em **Criar**. Para levar o arquivo como ele é, um ícone por
exemplo, toque em **Só copiar**.

> [!WARNING]
> Desinstalar o app apaga todos os projetos. Exporte ou publique no GitHub os
> que quiser guardar.

## Versões

**Versões**, no menu ⋮ do projeto, guarda como ele estava em cada momento, sem
internet.

- **Salvar versão** guarda os arquivos marcados e um texto seu.
- Tocar num arquivo mostra as linhas que entraram (`+`) e saíram (`−`).
- **Voltar para esta versão** deixa o projeto como era. O que não estava salvo
  vira uma versão antes, então nada se perde.

É um repositório git de verdade: no PC, o `git` abre o projeto exportado com o
histórico.

## GitHub

Na tela Versões:

- **Publicar no GitHub** cria um repositório, privado se você não mudar, e
  envia todas as versões, com o nome e o e-mail gravados nelas.
- **Enviar** manda as versões novas, e **Receber** traz as que vieram de outro
  aparelho. Se os dois lados mudaram o mesmo trecho, o app pergunta qual fica.
- **Baixar do GitHub**, no menu da lista de projetos, faz um projeto de um
  repositório seu ou de um link.

Para entrar, o app mostra um código, que você digita no site do GitHub. A senha
não passa pelo app.

## Gerar o jogo

**Gerar jogo**, no menu ⋮ do projeto, faz um destes, sem internet:

| Tipo | O que é |
|---|---|
| App Android (`.apk`) | instala em qualquer Android 7 ou mais novo, sem o MindStone |
| Página web (`.html`) | um arquivo só, que abre no navegador |

Um jogo sem Lua tem menos de 1 MB. Um erro em qualquer arquivo que ele usa
aparece com a linha: toque nele para abrir o editor ali.

Os [sons](som.md) e os [textos](distribuir.md#arquivos-de-texto) que o jogo usa
vão junto.

### project.cfg

As escolhas ficam no arquivo `project.cfg` do projeto:

| Linha | Significado |
|---|---|
| `main = main.ss` | o arquivo principal |
| `name`, `version`, `icon` | nome, versão mostrada e ícone (PNG) |
| `version_code` | cresce sozinho a cada app gerado |
| `package` | a identidade do app; não mude depois de distribuir |
| `add = fases, creditos.txt` | arquivos e pastas a mais para [`file.Read`](distribuir.md#arquivos-de-texto) |
| `processors = arm64` | só celulares de 64 bits: um jogo ainda menor |

O `mindstone build` do computador lê daqui `add` e `processors`.

### A chave

Os seus jogos são assinados com uma chave criada no primeiro app gerado. Se ela
se perder, os jogos já instalados não podem mais ser atualizados. Em **Chave de
assinatura**, no menu ⋮, salve uma cópia com senha e guarde-a bem: quem tiver
as duas pode fazer atualizações dos seus jogos.

## Terminal e console

O [console](console.md) roda StoneScript linha por linha. O terminal é um
[Linux de verdade](#linux-no-terminal), que já vem no app e abre na pasta do projeto,
com estes comandos a mais:

| Comando | Faz |
|---|---|
| `mindstone run ARQUIVO [ARGUMENTOS]` | roda o script, com os [argumentos](ferramentas.md) em `sys.args` |
| `mindstone run --text ARQUIVO [ARGUMENTOS]` | roda sem tela e mostra no terminal o que ele escreve; `--files PASTA` escolhe a pasta dos arquivos |
| `mindstone check ARQUIVO` | procura erros |
| `mindstone edit ARQUIVO` | abre no editor |
| `mindstone console` | vai para o console |
| `mindstone pkg …` | instala [pacotes](pacotes.md) |
| `mindstone build` | gera o app; com `--web`, a página |
| `mindstone storage` | pede acesso aos [arquivos do celular](#arquivos-do-celular) |
| `git status`, `git diff`, `git log` | o que mudou e as versões |
| `git commit -m "TEXTO"` | salva uma versão com tudo que mudou |
| `git restore ARQUIVO` | desfaz as mudanças de um arquivo |
| `git push`, `git pull`, `git clone LINK` | envia, recebe e baixa do GitHub |

O `git` da tabela é o do app, com a sua conta do GitHub. Se você instalar o do Alpine, `git`
passa a ser ele, e o do app continua em `mindstone git`.

### Linux no terminal

O terminal é o [Alpine Linux](https://alpinelinux.org), um Linux pequeno que já vem dentro
do app: não precisa de internet para abrir nem de root. Na primeira vez ele leva alguns
segundos para se preparar. Há cores, `Tab` completa nomes, `Ctrl+C` interrompe e os
programas de tela cheia funcionam. O `apk` instala outros programas:

```sh
apk search python      # procura
apk add python3 nano   # instala
python3 meu_script.py
nano main.ss           # um editor de tela cheia
apk add build-base     # compiladores de C e C++
```

Os projetos ficam em `~/projects` e os jogos gerados em `~/builds`. Cada projeto tem o
próprio terminal, que continua aberto quando você sai da tela; `exit` abre outro.

A barra tem as teclas que faltam no teclado do celular. `CTRL` e `ALT` valem para a
próxima tecla: toque em `CTRL` e digite `c`. Com dois dedos você muda o tamanho das
letras, e segurando o dedo no texto você copia e cola.

- Os programas rodam mais devagar que no Termux, porque cada acesso a arquivo passa
  por um tradutor, o `proot`.
- O Linux não é uma proteção: o que você instala nele roda com as permissões do app.
  Instale só o que você conhece.
- O Android pode fechar o app, com o que estiver rodando, quando ele fica em segundo plano.
- Nos projetos e em `/sdcard`, `ln` só funciona com `-s`: o Android não aceita links físicos.
- Ele não entra no backup do Android.
- **Refazer o Linux**, no menu ⋮, apaga tudo que foi instalado e começa de novo, sem tocar
  nos projetos.

### Terminal simples

Se o Linux não abrir no seu celular, o app usa um terminal simples, com o shell do Android.
Você também pode escolhê-lo em **Terminal simples, sem o Linux**, no menu ⋮. Nele não há
cores nem programas de tela cheia, e os comandos da tabela não funcionam com `|`, `>` nem
`&&`. O `^C` reinicia o shell. Ele tem dois comandos a mais:

| Comando | Faz |
|---|---|
| `wget LINK` | baixa um arquivo para a pasta atual; `-O NOME` escolhe o nome |
| `curl LINK` | mostra a resposta de um site; `-o ARQUIVO` guarda, e `-X`, `-H`, `-d` e `-I` funcionam como no PC |

Os dois só aceitam links `https://`, e guardam só dentro do projeto da pasta atual.

### Arquivos do celular

O Android esconde do app os arquivos que não são dele, como os de `/sdcard/Download`.
Para liberar, digite `mindstone storage`, permita o acesso na tela que se abre e volte.
Depois disso, `ls`, `cp` e `--files` funcionam em `/sdcard`.

Cuidado: com esse acesso, qualquer script que você rodar no app também pode ler,
mudar e apagar esses arquivos. Os jogos que você gera não recebem a permissão. Para
tirá-la, use as configurações do Android.

Quando um jogo aberto pela IDE termina, o console mostra os erros dele e o atraso
do som: quanto espera na fila, quanto leva até ser ouvido, se o Android souber
dizer, e quantas vezes falhou.
