# MindStone para Android

App com editor e interpretador de StoneScript. Ele usa o mesmo núcleo C++ do
`mindstone` de terminal (via NDK/JNI), então os scripts se comportam igual nos
dois.

- **Projetos**: cada jogo é uma pasta com seus scripts, módulos, pacotes e
  dados salvos. Dá para criar, renomear, duplicar, exportar e importar em
  `.zip` e apagar. Os exemplos do repositório vêm como projetos.
- **Arquivos** (☰): árvore com pastas, para criar, importar, renomear, mover,
  duplicar, copiar para fora do app e apagar.
- **Editor**: arquivos em abas, cores de sintaxe, números de linha, indentação automática,
  desfazer/refazer, barra com os símbolos difíceis de digitar no celular e
  verificação de erros enquanto você digita (toque na barra de status para ir
  ao erro).
- **Jogo**: tela cheia, com teclado físico e controle (sem botões na tela).
  A orientação segue `config.orientation`.
- **Versões** (menu ⋮ do projeto): guarda versões do projeto, mostra o que
  mudou e volta atrás, sem internet. É um repositório git de verdade.
- **GitHub** (em Versões): publica o projeto, envia e recebe versões. Na lista
  de projetos, **Baixar do GitHub** traz um repositório.
- **Gerar jogo** (menu ⋮ do projeto): faz do projeto um app Android ou uma
  página web, sem PC nem internet.
- **Console e terminal** (menu ⋮ da lista ou do projeto), em duas abas. As
  duas sessões continuam abertas quando você sai da tela.
- **Visual** Material 3, claro ou escuro como o sistema. No Android 12 ou mais
  novo, as cores acompanham o papel de parede.

## Projetos

Dentro da área privada do app (`~` no terminal):

| Pasta | O que tem |
|---|---|
| `projects/NOME/` | os arquivos do projeto, `project.cfg`, `packages.cfg`, `packages/` e o histórico (`.git/`) |
| `saves/NOME/` | o que os scripts do projeto gravam com `storage` |
| `packages/` | pacotes instalados com `mindstone pkg -g`, para todos os projetos |
| `builds/NOME/` | o último app e a última página gerados do projeto |
| `keys/` | a chave que assina os seus jogos |
| `linux/` | o Alpine do terminal e o que foi instalado nele |
| `git-autor` | o nome e o e-mail que vão nas versões |
| `github/` | o acesso à sua conta do GitHub, cifrado |

**Rodar** (▶) roda sempre o arquivo principal, mesmo com outro aberto. Ele fica
em `project.cfg`:

```
main = main.ss
```

Sem essa linha vale o `main.ss` ou, se só houver um script na pasta do
projeto, ele. Se houver vários, o app pergunta na primeira vez. Para trocar,
segure o arquivo em ☰ e escolha **Usar como principal**. **Rodar este arquivo**,
no menu ⋮, roda o script da aba atual.

Módulos em pastas são importados pelo caminho: `import sons/Passos` ou
`lua.Import("sons/mapa")`. Ao renomear ou mover um arquivo, o que ele salvou
com `storage` vai junto, mas confira os `import` que o usam. Os arquivos de
`packages/` abrem só para leitura, porque reinstalar um pacote desfaria as
mudanças.

### Exportar e importar

**Exportar .zip** gera uma pasta com o nome do projeto e tudo o que há nele,
inclusive os pacotes, mas sem os dados salvos do jogo. **Importar** aceita
esse zip, um zip feito no PC ou um script solto, e sempre cria um projeto novo.
Zips com mais de 5.000 arquivos ou 200 MB, ou com caminhos que saem da pasta,
são recusados. Os arquivos do histórico têm limite próprio, de 50.000.

Num projeto com versões, o app pergunta se o zip leva o histórico. Ele contém
as versões antigas e o nome e o e-mail de quem as fez: desmarque para mandar o
projeto a alguém sem isso.

**Desinstalar o app apaga todos os projetos.** Exporte ou publique no GitHub os
que quiser guardar.

### Versões

**Versões**, no menu ⋮ do projeto ou segurando o projeto na lista, guarda como
ele estava em cada momento. Tudo fica no celular, a não ser que você publique
o projeto no GitHub.

- **Começar a guardar versões** cria o histórico. Na primeira vez, o app pede
  um nome e um e-mail, que ficam gravados em cada versão de todos os projetos.
  Para trocá-los: menu ⋮ da tela.
- **Salvar versão** leva os arquivos marcados e o texto que diz o que você fez.
- Tocar num arquivo mostra as linhas que entraram (`+`) e saíram (`−`).
  **Desfazer mudanças** deixa só aquele arquivo como na última versão, e o que
  mudou nele se perde.
- Tocar numa versão mostra o que ela mudou. **Voltar para esta versão** deixa
  o projeto como era. Antes, o que não estava salvo vira uma versão, e a volta
  é outra: nada sai do histórico.

Entra tudo o que há na pasta do projeto, inclusive `packages/`. Ficam de fora
os dados salvos, os jogos gerados, a chave, atalhos (`ln -s`), pastas vazias e
o que um `.gitignore` mandar. O que fica de fora também não é tocado ao voltar.
Voltar ou desfazer não muda `package` nem
`version_code`, para o jogo continuar o mesmo para quem já o instalou.
**Duplicar** leva o histórico junto.

No PC, o `git` abre o projeto exportado com o histórico. Um projeto vindo de lá
também abre aqui. Se ele estiver fora de um ramo ou no meio de uma junção, dá
para ver o histórico, mas não para salvar. O app não cria nem troca ramos.

### GitHub

Serve para ter uma cópia fora do celular e continuar o mesmo jogo no PC ou em
outro aparelho.

- **Entrar:** o app mostra um código, que você digita no site do GitHub. Sua
  senha não passa pelo app. A permissão pedida vale para todos os seus
  repositórios, porque o GitHub não oferece uma menor a este tipo de app; o app
  só mexe nos que você escolher.
- **Publicar no GitHub** cria um repositório, privado se você não mudar, e
  envia todas as versões do projeto, com o nome e o e-mail gravados em cada
  uma. Dá para usar nas próximas o e-mail anônimo que o GitHub oferece. As
  antigas não mudam.
- **Enviar** manda as versões salvas. O que ainda não virou versão não vai. Se
  houver versões novas no GitHub, o app pede para receber antes: ele nunca
  apaga nada de lá.
- **Receber** junta o que veio com o que está aqui. O que não estava salvo
  vira antes a versão "Antes de receber". Mudanças em arquivos ou em linhas
  diferentes se juntam sozinhas. Se os dois lados mudaram o mesmo trecho, o
  app pergunta, arquivo por arquivo, qual fica; o outro continua no histórico.
- **Baixar do GitHub**, no menu ⋮ da lista de projetos, faz um projeto de um
  repositório seu ou de um link. Um repositório público não exige entrar. Vem
  só o ramo principal, com até 5.000 arquivos e 200 MB.
- **Desligar do GitHub** esquece o endereço. O projeto e o repositório
  continuam, cada um por si.
- **Sair do GitHub**, no menu ⋮ de Versões, apaga o acesso do celular. Para
  cancelá-lo também no site: **Settings → Applications → Authorized OAuth Apps**.

Ao receber, `package` continua o deste celular e `version_code` fica com o
maior número, para o jogo instalado sempre poder atualizar.

O acesso fica cifrado com uma chave que o Android guarda e não entrega, fora
dos backups, dos zips e dos jogos. O app só o envia a `github.com` e
`api.github.com`, mesmo que um projeto importado aponte para outro site.

O GitHub recusa o envio de versões que mudam `.github/workflows`, porque o app
não pede essa permissão. Envie essas pelo PC.

### Vindo de uma versão sem projetos

Na primeira abertura, os scripts soltos viram o projeto **Meus scripts**, com
os pacotes e tudo o que os jogos já tinham salvado. Nada é apagado. O que não
for reconhecido em `storage/` fica onde está.

## Gerar jogo

No menu ⋮ do projeto, ou segurando o projeto na lista. Escolha o nome, a
versão e o ícone, toque em **Gerar** e depois em **Instalar**,
**Compartilhar** ou **Salvar**. Um erro em qualquer arquivo que o jogo usa
aparece com o arquivo e a linha; toque nele para abrir o editor ali.

- **App Android** (`.apk`): funciona no Android 7 ou mais novo, sem o
  MindStone instalado e sem nenhuma permissão. Na primeira vez, o Android pede
  para permitir que o MindStone instale apps. O Play Protect pode avisar que
  não conhece o app, porque ele não vem da loja: confira se foi você quem o
  gerou e continue.
- **Página web** (`.html`): um arquivo só, que abre em qualquer navegador. Para
  jogar por um link, inclusive no iPhone, ponha o arquivo num site, como o
  GitHub Pages ou o itch.io (que o quer com o nome `index.html`).

O app leva só o que o jogo usa, e a tela diz o que foi junto depois do tamanho:

| O que vai | Quando | Quanto pesa |
|---|---|---|
| A tela do jogo, o som e o motor de StoneScript | sempre | 0,9 MB |
| Lua | se a palavra `lua` aparecer em algum script do jogo, fora de linhas que começam com `//` | mais 0,3 MB |
| Um motor para cada processador | celulares de 64 e de 32 bits; veja `processors` abaixo | já contado |

A IDE nunca vai junto. Instalado, o jogo ocupa mais que o arquivo, porque o
Android descompacta o motor: o Cripta tem 0,9 MB e ocupa perto de 1,9 MB.

As escolhas ficam em `project.cfg` e vão junto no `.zip`:

```
name = Cripta
version = 1.0
version_code = 3
package = io.github.mindstone.game.cripta
icon = icone.png
```

O `package` é a identidade do jogo no Android. Ele é escolhido no primeiro app
gerado e não muda se você renomear o projeto, para a versão nova atualizar a
antiga sem perder os dados salvos. A cópia feita com **Duplicar** é outro jogo.
O `version_code` cresce sozinho a cada app gerado. Se você renomear um script
pelo app, uma linha `save.NOVO = ANTIGO` guarda o nome com que ele salva, para
quem já tem o jogo não perder o progresso ao atualizar. Renomear com `mv` no
terminal não faz isso.

Os textos que os scripts leem com `file.Read("caminho")` vão junto. Se o
caminho é montado com o jogo rodando, diga o que levar:

```
add = fases, creditos.txt
```

Para um jogo ainda menor, escreva você mesmo no `project.cfg`:

```
processors = arm64
```

O Cripta fica com menos de 0,5 MB, mas não instala em celulares de 32 bits,
que são os mais antigos. Os valores são `arm64`, `arm` ou os dois, separados
por vírgula, que é o mesmo que não ter a linha. Emuladores de PC com
processador x86 podem não instalar os jogos.

### A chave dos seus jogos

Todos os seus jogos são assinados com uma chave criada no primeiro app gerado.
Ela existe só neste celular e não vai para o backup do Google. **Se ela se
perder, os jogos já instalados não podem mais ser atualizados**: é preciso
desinstalar cada um, o que apaga os dados salvos.

Em **Chave de assinatura** (menu ⋮ da lista ou da tela Gerar jogo) dá para
salvar uma cópia, um arquivo `.p12` com senha, e restaurá-la em outro celular.
Sem a senha a cópia não serve, e ninguém consegue recuperá-la. Quem tiver a
cópia e a senha pode fazer atualizações dos seus jogos: não compartilhe.

Para usar a mesma chave no PC, com `mindstone build --key chave.pem`:

```sh
openssl pkcs12 -in mindstone-chave.p12 -nodes -legacy -out chave.pem
```

O `-legacy` é para o OpenSSL 3; num mais antigo, ou no do macOS, tire-o.

## Console

É o mesmo console do `mindstone` sem arquivo: digite StoneScript linha por
linha. Uma expressão sozinha mostra o valor (`1 + 2`, `math.Sqrt(9)`), e blocos
(`?`, `func`, `for`) terminam com uma linha vazia. Comandos: `.help`, `.vars`,
`.config`, `.load ARQUIVO`, `.run ARQUIVO`, `.reset`, `.clear` e `.quit`.

`.lua CÓDIGO` roda uma linha de Lua, por exemplo `.lua 2^10` ou
`.lua stone.vidas = 5`, que muda a variável `vidas` do console. Os scripts
usam Lua com `lua.Run`, `lua.Eval` e `lua.Import` (veja o README principal).

Quando um jogo rodado pelo app termina, o console mostra um resumo com os erros
de execução que aconteceram (cada mensagem uma vez).

O console vê os módulos e pacotes do projeto de onde foi aberto. Abrir em outro
projeto o reinicia, com um aviso.

## Terminal

É o shell do próprio Android (`/system/bin/sh`), aberto na pasta do projeto
(`~/projects/NOME`, também em `$MINDSTONE_PROJECT`). Aberto pela lista, começa
em `~/projects`. Ao vir de outro projeto, ele muda de pasta, a não ser que um
comando esteja rodando. Nomes com espaço vão entre aspas. Comandos como `ls`, `cat`, `cp`,
`mv`, `mkdir` e `grep` funcionam. Além deles:

| Comando | O que faz |
|---|---|
| `mindstone run ARQUIVO [ARGUMENTOS]` | roda o script como jogo, com os argumentos em `sys.args` |
| `mindstone run --text ARQUIVO [ARGUMENTOS]` | roda sem tela e mostra no terminal o que ele escreve; `--files PASTA` escolhe a pasta em que `file` trabalha |
| `mindstone check ARQUIVO` | procura erros de sintaxe |
| `mindstone edit ARQUIVO` | abre no editor (textos de qualquer projeto) |
| `mindstone console` | vai para a aba do console |
| `mindstone pkg …` | instala pacotes em `packages/` da pasta atual (veja o README principal) |
| `mindstone build` | gera o app do projeto da pasta atual; com `--web`, a página |
| `mindstone storage` | pede acesso aos arquivos do celular, em `/sdcard` |
| `mindstone version` | mostra a versão |
| `git status` / `git diff [ARQUIVO]` | mostra os arquivos ou as linhas que mudaram |
| `git log` | lista as versões |
| `git commit -m "TEXTO"` | salva uma versão com tudo que mudou |
| `git restore ARQUIVO` | desfaz as mudanças de um arquivo (um arquivo novo não é apagado) |
| `git push` / `git pull` | envia e recebe versões pelo GitHub; havendo escolhas a fazer, `git pull` não muda nada e manda abrir Versões |
| `git clone LINK` | baixa um repositório do GitHub como projeto |
| `clear` / `exit` | limpa a tela / reinicia o shell |

O `git` do app só tem os comandos acima e, fora o `git clone`, vale para projetos que
já guardam versões. `^C` cancela o que está usando a internet.

Os pacotes instalados na pasta do projeto funcionam nos scripts e no
console dele com `import nome`; com `mindstone pkg -g`, vão para `~/packages` e
valem para todos os projetos. Por causa dos pacotes e do GitHub, o app pede a
permissão de internet. Os jogos gerados não a têm.

`mindstone storage` pede o acesso a todos os arquivos (`MANAGE_EXTERNAL_STORAGE`, ou
leitura e escrita até o Android 10). O app só pede quando a pessoa usa esse comando,
porque os scripts rodados aqui passam a alcançar os mesmos arquivos. Os jogos gerados
não têm a permissão.

### O Linux do terminal

O terminal é o [Alpine](https://alpinelinux.org). A base dele vai no APK, uma para cada
tipo de processador, e é descompactada em `linux/alpine` na primeira vez. Para trocar a
versão, mude em `app/build.gradle.kts` o número e os quatro SHA-256, publicados ao lado
de cada arquivo. Quem já tem o Linux instalado continua com o que tem, e pode usar
`apk upgrade`.

Um app só pode executar os arquivos que vieram na instalação, na pasta das
bibliotecas. Por isso o [`proot`](https://github.com/termux/proot) e o carregador
dele vão no APK como `libproot.so` e `libproot_loader.so`: eles põem os programas do
Alpine na memória e traduzem os caminhos. Dentro do Alpine aparecem `/root/projects`,
`/root/builds`, `/sdcard` e `/storage`. As pastas `keys/` e `github/` não aparecem,
mas isso não é uma proteção: o que roda ali tem as permissões do app.

A tela e o pseudo-terminal são os do Termux, no módulo `terminal/`. Cada projeto tem uma
sessão (`LinuxTerminal.kt`), que dura enquanto o app estiver aberto.

`mindstone` e `git` dentro do Linux são um programa pequeno, `linux/mindstone.c`: ele
pede ao app por um soquete local, que só aceita processos do próprio app, e mostra a
resposta. Os comandos estão em `AppCommand.kt` e valem para os dois terminais. Se o `git`
do Alpine estiver instalado, é ele que roda.

Os servidores de DNS são os da rede do celular, e para lê-los o app usa a permissão
`ACCESS_NETWORK_STATE`, que o Android dá sem perguntar.

### Terminal simples

Se o Linux não abrir, ou se a pessoa escolher no menu ⋮, o terminal é o shell do Android,
linha por linha (`ShellSession`, em `Sessions.kt`). Nele os programas veem a saída como
arquivo, então não há cores nem programas de tela cheia, e os comandos do app não
funcionam com `|`, `>` nem `&&`. Enquanto um comando roda, o que você digita vai para a
entrada dele. O botão `^C` (ou Ctrl+C num teclado físico) interrompe o comando
reiniciando o shell, na mesma pasta. ↑ e ↓ andam pelo histórico.

Os exemplos viram projetos só na primeira abertura. Depois de atualizar o app,
**Exemplos**, no menu ⋮ da lista, cria um projeto novo com o que você escolher.

Exemplos que vêm no app: Hello, Snake (cobrinha), Ilha, Sons, Piano, que grava
o que você toca e copia a música como código, e Cripta, um
tiro em primeira pessoa com corredores, três fases e monstros, feito todo em
StoneScript. Na Cripta: analógico esquerdo anda, direito vira, R2 atira, L1
corre, Share mostra o mapa e Options pausa. No teclado: WASD ou setas, Espaço
atira, Shift corre, Tab mostra o mapa e P pausa. Na tela de toque: arraste no
lado esquerdo para andar e no direito para mirar. Segure ATIRAR e arraste sem
soltar para mirar enquanto atira. Os botões aparecem no primeiro toque.

Android 7.0 ou mais novo (API 24).

## Controles

O app não desenha botões próprios: use um teclado físico, um controle
(testado com DualShock 4), a tela de toque ou um mouse, que cada script lê do
seu jeito com os globais `touch` e `mouse` (seções 15.7 e 15.8 da
especificação). O botão principal do mouse também conta como toque.

| Ação do `key` | Teclado | DualShock 4 |
|---|---|---|
| `left` `right` `up` `down` | setas ou WASD | direcional ou analógico esquerdo |
| `primary` | Enter, Espaço | ✕ |
| `back` | X | ○ |
| `ability1`, `ability2` | Q, E | □, △ |
| `bumpL`, `bumpR` | Z, C | L1, R1 |
| sair do jogo | Esc ou Voltar | PS |

Além dessas ações, os scripts podem ler qualquer tecla e qualquer botão,
analógico ou gatilho com `keyboard` e `gamepad` (seção 15.6 da
especificação). Exemplo:

```
?gamepad.Pressed(triangle) | keyboard.Pressed(space)
  pular()
x = x + gamepad.lx * 2
>`0,0,digitado: @keyboard.text@
```

No editor, com teclado físico: Tab indenta, Ctrl+S salva, Ctrl+Z desfaz,
Ctrl+Y ou Ctrl+Shift+Z refaz, Ctrl+W fecha a aba, Ctrl+R ou F5 roda o projeto.

## Assinatura fixa (para atualizar sem desinstalar)

O Android só instala uma versão nova por cima da antiga se as duas forem
assinadas com **a mesma chave** e tiverem o mesmo ID (`io.github.alerrandrov.mindstone`).
Por isso o projeto usa uma chave de release única, guardada nos *Secrets* do
GitHub. O CI assina todo APK de release com ela.

### Criar a chave (uma vez só)

Na sua máquina, com um JDK instalado:

```sh
android/tools/create-release-key.sh ~/chaves/mindstone-release.jks
```

O script pede uma senha, cria a chave e mostra o que cadastrar no GitHub:

| Secret | Valor |
|---|---|
| `MINDSTONE_KEYSTORE_BASE64` | conteúdo do arquivo `.base64.txt` gerado |
| `MINDSTONE_KEYSTORE_PASSWORD` | a senha |

Cadastre em **Settings > Secrets and variables > Actions > New repository
secret**, ou com o GitHub CLI:

```sh
gh secret set MINDSTONE_KEYSTORE_BASE64 < ~/chaves/mindstone-release.jks.base64.txt
gh secret set MINDSTONE_KEYSTORE_PASSWORD
```

Depois apague o `.base64.txt` e **faça backup do `.jks` e da senha**. Sem
eles, não há como publicar atualizações: quem tem o app instalado teria que
desinstalar (perdendo os projetos que não exportou) para instalar a versão nova.

Opcionais, só se você usar uma chave criada de outro jeito:
`MINDSTONE_KEY_ALIAS` (padrão `mindstone`) e `MINDSTONE_KEY_PASSWORD`
(padrão: a mesma senha da keystore).

### Como o CI usa a chave

O workflow `.github/workflows/android.yml`:

- Em push na `main` e em execuções manuais, gera o APK de release assinado
  com a chave fixa e o APK de depuração.
- Quando a versão no `CMakeLists.txt` muda na `main` e todos os testes passam,
  inclusive os dos emuladores, o `release.yml` põe esse APK assinado no Release
  do GitHub, como `mindstone-android.apk`, junto com os binários do `mindstone`.
- Em pull requests, gera só o APK de depuração. A chave nunca fica disponível
  para código que ainda não foi aceito.
- Mostra no resumo da execução a impressão digital SHA-256 do certificado.
  Ela tem que ser sempre a mesma.
- Usa o número da execução como `versionCode`, que precisa crescer a cada
  versão. Não renomeie o arquivo do workflow, ou a contagem recomeça.

Os APKs de cada execução ficam em **Actions > execução > Artifacts**:

- `mindstone-0.4.0.N.apk`: versão assinada, que atualiza por cima da anterior.
- `mindstone-debug-N.apk`: versão de depuração. Ela usa outro ID
  (`…mindstone.debug`), então é instalada ao lado da versão normal, sem
  conflito.

## Compilar localmente

Precisa do JDK 17+ e do Android SDK (o Gradle baixa o NDK e a plataforma
sozinho).

```sh
cd android
echo "sdk.dir=$HOME/Android/Sdk" > local.properties   # caminho do seu SDK
./gradlew assembleDebug
# APK em app/build/outputs/apk/debug/
```

Para um APK de release assinado localmente:

```sh
export MINDSTONE_KEYSTORE=~/chaves/mindstone-release.jks
export MINDSTONE_KEYSTORE_PASSWORD='sua senha'
./gradlew assembleRelease
```

O Gradle baixa também o código da [libgit2](https://libgit2.org), que faz as
versões, confere o SHA-256 e o descompacta com `tar`:

| | |
|---|---|
| Versão | 1.9.6 |
| Código | <https://github.com/libgit2/libgit2/archive/refs/tags/v1.9.6.tar.gz> |
| SHA-256 | `a88a42a4ea9bdab7aa8686eead3bf7d9c6dd74529caca16ab22eaa92433d31d9` |
| Licença | GPL 2 com uma exceção que permite usá-la em programas de qualquer licença; o texto vai no app, em `assets/licenses/libgit2.txt` |

O terminal com Alpine usa outros dois, compilados por
`app/src/main/cpp/linux/CMakeLists.txt`. Só o app da IDE os leva. As duas mudanças
estão nesse arquivo: o proot recusa links físicos fora do Alpine, porque imitá-los
deixaria arquivos ocultos nos projetos, e responde a `getrandom`, de que o `git` do
Alpine precisa e que o Linux de alguns celulares com Android 7 não tem:

| | proot, do Termux | talloc, do Samba |
|---|---|---|
| Versão | 5.1.107.107 | 2.6.0 |
| Código | <https://github.com/termux/proot/archive/refs/tags/v5.1.107.107.tar.gz> | <https://www.samba.org/ftp/talloc/talloc-2.6.0.tar.gz> |
| SHA-256 | `ed0dbddc810ec2fab480c0f31b93aeba1623b7e7965a493245477bba9cec5696` | `26e4cfaaf37ef924b453079fcc08ef5deb612caf6579b11fe29ebedd6f60d93d` |
| Licença | GPL 2 ou mais nova; `assets/licenses/proot.txt` | LGPL 3 ou mais nova; `assets/licenses/talloc.txt` |

Do [termux-app](https://github.com/termux/termux-app) 0.118.3 são usadas só as duas
bibliotecas de terminal, sem mudanças, compiladas pelo módulo `terminal/`. Elas têm a
licença Apache 2.0 (`assets/licenses/termux.txt`), e o resto daquele projeto, que não é
usado, a GPL 3. Os programas da base do Alpine e as licenças deles estão em
`assets/licenses/alpine.txt`.

A libgit2 é usada sem mudanças e não abre conexões: quem fala com o GitHub é o app,
pelo HTTPS do Android. Os jogos gerados não a levam. No PC, os
testes dela rodam com `cmake -DMINDSTONE_BUILD_GIT=ON`.

### GitHub no seu próprio app

O app se identifica no GitHub com o **Client ID** de um OAuth App. Ele é
público e fica em `app/src/main/res/values/github.xml`. Sem ele, o app compila e
funciona, mas não entra em contas. Para usar o seu:

1. No GitHub: **Settings → Developer settings → OAuth Apps → New OAuth App**.
2. Dê um nome e ponha o endereço do seu repositório nos dois campos de link.
3. Marque **Enable Device Flow** e salve.
4. Copie o Client ID para `github_client_id`.

Não crie um Client secret: o app não o usa, e ele nunca deve ir para o código.

### Com a página web

Para o app gerar páginas, ele precisa da base `mindstone-web.html`. O Gradle a
pega de `build-web/` na raiz do repositório (veja *Compilar* na seção web do
README principal) ou de `-Pmindstone.webRuntime=CAMINHO`, a partir de
`android/`. Sem ela, o app compila do mesmo jeito e só não oferece a página. O
CI sempre a inclui.

## Testes de interface

`app/src/androidTest` tem testes que usam o app de verdade com o UI
Automator: lista de projetos, atualização dos scripts antigos, importação,
abas, árvore de arquivos, editor (erro, desfazer, barra de símbolos, Tab,
Ctrl+Z), console e terminal, jogos em paisagem e retrato, teclado e controle
(botão, analógico, Esc e PS), erros de execução e de sintaxe, `loc.Leave()`
e a Cripta (desenho e controle). Eles conferem os pixels da tela para garantir
que o jogo desenhou, e salvam uma captura de cada etapa, com todas as telas em
claro e escuro.

Depois deles, o CI instala jogos feitos pelo `mindstone build` do PC e um feito
dentro do próprio app, atualiza este por cima para conferir que os dados
continuam, e joga no Chromium a página gerada no emulador.

O `git` do PC também confere um histórico feito no emulador.

As telas do GitHub usam um site de mentira, dentro do próprio teste: nenhuma
conta de verdade é usada. No PC, `ctest -R git_remote` envia e recebe com o
`git` de verdade.

As regras de projetos, arquivos, zip, chave, versões e cores têm testes que não precisam de
aparelho (`app/src/test`): `./gradlew testDebugUnitTest`.

O CI roda esses testes em emuladores com Android 7.0 (API 24), 11 (API 30) e
16 (API 36). As capturas, o logcat e o relatório ficam em **Actions >
execução > Artifacts** (`emulator-api24`, `emulator-api30`, `emulator-api36`).

Para rodar num aparelho ou emulador conectado:

```sh
cd android
./gradlew connectedDebugAndroidTest
```

## Onde ficam os dados

Os projetos e o que os jogos salvam ficam na área privada do app e entram no
backup automático do Android, que guarda no máximo 25 MB por app. Use
**Exportar .zip** para tirar um projeto do app, ou **Salvar cópia em…** para um
arquivo. Os jogos gerados, a chave de assinatura e o Alpine não entram nesse backup.

## Jogos feitos com `mindstone build`

São dois apps neste projeto Gradle, com o código do jogo em comum:

| Pasta | O que é |
|---|---|
| `player/` | a tela do jogo, a entrada, o som e a ponte com o motor; os dois apps compilam estes arquivos |
| `app/` | o MindStone: a IDE, que roda os jogos com a mesma tela |
| `game/` | o app que vira os jogos: só a tela, sem Material, com dois motores por processador (`libmindstone_jni.so` sem Lua e `libmindstone_lua.so` com) |

O APK de `game/` vai dentro do MindStone, em `assets/mindstone-game.apk`. O
`mindstone build`, no celular ou no PC (`--runtime mindstone-android.apk`, veja
o [README](../README.md#android)), tira-o de lá, põe o jogo em
`assets/game.msb`, deixa só o motor de que ele precisa e assina.

A tela de entrada dos jogos se chama `io.github.alerrandrov.mindstone.MainActivity`
desde a primeira versão. **Não mude esse nome**: o Android o guarda, e o ícone
dos jogos já instalados sumiria da tela inicial ao atualizar.

`tools/check-game-base.sh` confere o app de `game/`, e o CI também recusa um
Cripta com 1 MB ou mais.

No CI, os emuladores também instalam dois jogos gerados assim a partir do APK de
depuração, um com Lua e outro sem, ao lado do MindStone (`tools/test-game-apk.sh`), e conferem que os
dois rodam.
