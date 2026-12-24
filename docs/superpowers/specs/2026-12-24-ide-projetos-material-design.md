# IDE Android: projetos, arquivos e Material You

Data: 2026-12-24. Situação: aguardando aprovação.

Itens marcados com **(proposta)** são decisões de quem escreveu este
documento, ainda não discutidas uma a uma. Os outros foram combinados.

## Por que

Quem usa o app quer fazer **um jogo inteiro só com o celular**. Hoje o app
mostra arquivos soltos de uma única pasta, não abre subpastas nem pacotes no
editor e não sabe quais arquivos formam um jogo. Sem isso, não há como
empacotar o jogo nem usar git no celular.

Esta é a primeira de quatro etapas, cada uma com o seu próprio documento:

1. **Projetos e arquivos, em Material You** (este documento)
2. Build no celular (APK e página web)
3. Git local
4. GitHub

## Objetivos

- Cada jogo é um projeto: uma pasta com arquivos, subpastas, módulos Lua e
  pacotes.
- Criar, abrir, organizar, rodar, exportar e importar projetos sem sair do app.
- Visual Material You: cores do papel de parede no Android 12+, paleta fixa
  nos anteriores, temas claro e escuro conforme o sistema.
- Nenhum script nem dado salvo se perde na atualização.

## Fora desta etapa

- Build, git e GitHub (etapas 2 a 4).
- Busca, substituição e autocompletar.
- Tela própria para pacotes: instalar e remover continua no terminal.
- Corrigir os `import` sozinho quando um arquivo muda de nome ou de lugar.
- Pasta visível para outros apps e tela dividida em tablets.

## O que seria um fracasso

- A atualização apagar scripts ou o progresso salvo nos jogos.
- O jogo rodar diferente no app e no PC.
- Editor, console ou jogo ficarem piores do que hoje por causa do visual.

## Caminhos considerados

| Caminho | A favor | Contra |
|---|---|---|
| **A. Material 3 oficial, mantendo as telas atuais (escolhido)** | Componentes e cores prontos, acessíveis; editor, console e jogo aproveitados | Primeira dependência do app; o APK e os jogos gerados crescem |
| B. Imitar à mão | App pequeno, sem dependências | Mais código para manter; só parecido |
| C. Refazer em Jetpack Compose | Caminho moderno | Reescreve o que funciona; o editor teria de ser encaixado ou refeito |

A foi escolhido por dar o visual de verdade sem mexer no que já foi testado.

**Medição antes de tudo (proposta):** o primeiro passo é incluir a biblioteca,
usá-la numa tela e comparar o APK de release (com encolhimento) antes e
depois. Se crescer mais de 3 MB, o trabalho para e a decisão volta a quem
pediu.

## Onde as coisas ficam

Tudo na área privada do app (`files/`):

```
files/projects/Cripta/          o projeto; é o que vai no .zip
    project.cfg                 main = main.ss
    main.ss  mapa.lua  sons/Passos.ss
    packages.cfg  packages/     como hoje, um por projeto
files/saves/Cripta/             o que os jogos salvam (storage)
files/packages/                 pacotes globais (pkg -g), como hoje
```

- O nome do projeto é o nome da pasta. Aceita letras (com acento), números,
  espaço, `-` e `_`, até 60 caracteres. Dois projetos não podem ter nomes que
  só mudem maiúsculas. **(proposta)**
- `project.cfg` usa o formato `chave = valor` e fica dentro do projeto, para
  acompanhar o zip e, depois, o git e o build. **(proposta)**
- **Principal:** o `main` de `project.cfg`; se faltar ou não existir,
  `main.ss`; se também não existir e houver um só script StoneScript na raiz,
  é ele; senão o ▶ pergunta qual é e grava a escolha. **(proposta)**
- Desinstalar o app apaga tudo. O app avisa isso no menu "Sobre" e perto de
  Exportar. **(proposta)**

### Dados salvos: mudança pequena no motor

Hoje o arquivo de `storage` recebe o nome do **caminho completo** do script.
Mudar o script de pasta ou renomear o projeto faria o jogo "esquecer" o que
salvou. **(proposta)**

- `Runtime::Options` ganha uma pasta-base opcional. Com ela, um script dentro
  da pasta usa o caminho relativo (`sons/Passos.ss`) como nome.
- Sem ela, nada muda: terminal do PC, web e jogos empacotados seguem iguais.
- O app informa a pasta do projeto como base. A regra de `import` não muda.
- Hoje o JNI descobre a pasta de pacotes globais pela pasta-mãe do `storage`;
  como o `storage` muda de lugar, ela passa a ser informada à parte.
- Renomear ou mover um arquivo pelo app leva junto os dados dele. Apagar um
  projeto apaga os dados salvos, com aviso.

## Atualização de quem já usa o app

Na primeira abertura, antes de mostrar a lista:

1. `files/scripts` inteira (com `packages/` e `packages.cfg`) vira
   `files/projects/Meus scripts`, renomeando a pasta, sem cópia.
2. Os arquivos de `files/storage` daqueles scripts passam para
   `files/saves/Meus scripts` com o nome relativo. O nome antigo pode começar
   por `/data/user/0/...` ou `/data/data/...`; os dois são reconhecidos.
3. O que não for reconhecido fica onde está. Nada é apagado.

Se o app for interrompido no meio, a próxima abertura termina o que faltou.
"Meus scripts" costuma ter vários jogos independentes: o primeiro ▶ pergunta
o principal, e "Rodar este arquivo" roda qualquer um.

Numa instalação nova, cada exemplo (`cripta`, `hello`, `snake`) vira um
projeto com `main.ss`. **(proposta)**

## Telas

### Projetos (tela inicial)

```
 Projetos                 ⋮
┌──────────────────────────┐
│ Cripta                   │
│ 6 arquivos · hoje        │
├──────────────────────────┤
│ Meus scripts             │
│ 4 arquivos · ontem       │
└──────────────────────────┘
              [+ Novo projeto]
```

- Ordem: mexido por último primeiro. A contagem ignora `packages/`.
- Tocar abre o projeto. Segurar mostra: rodar, renomear, duplicar, exportar
  .zip, apagar (com confirmação).
- Novo projeto pede o nome e cria `main.ss` a partir do modelo atual.
- Menu ⋮: importar, terminal, console, sobre.
- Lista vazia: explica e oferece criar ou importar.

### Projeto (editor)

```
 ☰  Cripta             ▶  ⋮
┌──────────────────────────┐
│ main.ss • │ mapa.lua     │
├──────────────────────────┤
│ 1  import sons/Passos    │
│ 2  var mapa = lua.Import…│
├──────────────────────────┤
│ ⇥ ? : > @ ^ " ( ) …      │
│ ✓ sem erros        lin 2 │
└──────────────────────────┘
```

- **Abas:** cada uma guarda texto, cursor e desfazer. O ponto marca o que não
  foi salvo; um × fecha. Trocar de aba não salva; sair da tela, rodar ou abrir
  o terminal salva todas, como hoje. Ao voltar ao projeto, as abas reabrem.
- **▶** salva tudo, verifica o principal e o arquivo aberto, e roda o
  principal. Se houver erro, abre o arquivo na linha e não roda.
- **Menu ⋮:** desfazer e refazer (fora do menu quando couberem), rodar este
  arquivo, salvar, erros, compartilhar, console, terminal, exportar projeto.
  "Rodar este arquivo" não aparece para Lua.
- **Atalhos de teclado** atuais continuam. Voltar fecha a gaveta, se estiver
  aberta; senão volta aos projetos.
- **Arquivo mudado por fora** (terminal, pacotes): ao voltar para a tela, a
  aba recarrega. Se ele foi apagado, a aba fecha com um aviso.

### Gaveta de arquivos (☰)

- Árvore com pastas que abrem e fecham; pastas primeiro, em ordem alfabética.
  O principal tem um ▶. Arquivos começados por ponto não aparecem.
- Topo: novo arquivo, nova pasta, importar arquivo.
- Segurar um item: renomear, mover para…, duplicar, usar como principal (só
  StoneScript), salvar cópia em…, apagar (com confirmação). Em pasta: novo
  arquivo aqui, nova pasta aqui, renomear, mover, apagar.
- Novo arquivo escolhe StoneScript ou Lua, com os modelos de hoje, ou outro
  nome completo.
- Nomes: letras sem acento, números, `_`, `-` e `.`, porque viram nomes de
  `import`. Renomear ou mover um script lembra de conferir os `import`; se for
  o principal, `project.cfg` acompanha.
- Abre no editor arquivos de texto UTF-8 de até 1 MB; os outros oferecem
  compartilhar. **(proposta)**
- `packages/` abre só para leitura, porque reinstalar apaga mudanças.
  **(proposta)**

### Console e terminal

- Abrem no projeto atual. O terminal começa em `~/projects/Cripta`; ao vir de
  outro projeto, muda de pasta se nenhum comando estiver rodando.
- O console enxerga os módulos e pacotes do projeto. Mudar de projeto o
  reinicia, com uma linha avisando. **(proposta)**
- Abertos da lista de projetos, começam em `~/projects`, sem projeto.
- `mindstone run` num arquivo de um projeto usa os módulos e os dados salvos
  dele. `mindstone edit` abre qualquer arquivo de texto de um projeto.

### Jogo

A tela do jogo não muda: fundo preto, tela cheia, sem cores do Material. Um
APK gerado pelo `mindstone build` abre direto no jogo, sem criar projetos nem
rodar a atualização.

## Exportar e importar

- **Exportar** gera `Cripta.zip` com uma pasta `Cripta/` dentro, incluindo
  pacotes e `project.cfg`. Não inclui dados salvos. Abre a tela do Android
  para escolher onde gravar; "Compartilhar" fica para outra etapa.
- **Importar** na lista de projetos aceita `.zip`, que vira um projeto novo, e
  script solto (`.ss`, `.txt`, `.stone`), que vira um projeto com ele como
  principal. Na gaveta, importar põe o arquivo dentro do projeto.
- O nome vem da pasta única dentro do zip, ou do nome do arquivo. Se já
  existir, vira "Cripta 2". Importar nunca escreve sobre um projeto.
- **Segurança:** recusa caminhos absolutos, com `..` ou `\`, mais de 5.000
  arquivos ou mais de 200 MB descompactados. **(proposta)** Extrai numa pasta
  temporária e só então a move para `projects/`; um erro não deixa projeto
  pela metade.

## Material You

- Biblioteca `com.google.android.material`, tema `Material3.DayNight` sem
  barra, com cores dinâmicas ligadas nas telas do IDE. É a única dependência
  adicionada, com o que ela própria traz.
- Paleta fixa para o Android 7 a 11: gerada a partir do azul atual
  (`#4FC3F7`), em claro e escuro.
- Editor, console e terminal usam as superfícies do tema. As cores de sintaxe
  e as do terminal são fixas, com uma versão para cada tema e contraste mínimo
  de 4,5:1 sobre o fundo.
- Alvos de toque de 48 dp e descrição em todos os botões só com ícone.
- A fonte do código continua monoespaçada.

## Limites a respeitar

- Android 7 (API 24) ou mais novo; textos em português.
- Assinatura e identificador do app não mudam: instala por cima da versão
  atual.
- O app continua sendo a base dos jogos gerados. A biblioteca nova traz
  componentes registrados com o nome do pacote; o gerador precisa renomeá-los
  para que dois jogos e o IDE convivam no mesmo celular.
- O motor não ganha dependências.
- Ler e gravar arquivos grandes, exportar e importar não travam a tela.

## Como saber que está pronto

Automático (motor no PC e telas nos emuladores com Android 7, 11 e 16):

- `storage` com pasta-base: mover a pasta mantém os dados; sem ela, os nomes
  são os de hoje.
- Atualização: com scripts, pacotes e dados salvos antigos, tudo aparece em
  "Meus scripts" e o jogo lê o que tinha salvado; repetir não muda nada.
- Criar projeto, módulo em subpasta e módulo Lua; rodar com o módulo aberto
  executa o principal.
- Abas, ponto de não salvo, reabertura, recarga após mudança no terminal.
- Renomear, mover, duplicar e apagar arquivo, pasta e projeto.
- Exportar, apagar e importar devolve arquivos idênticos; zips perigosos são
  recusados sem deixar restos.
- Dois jogos gerados e o IDE instalados juntos, todos abrindo.
- Os testes atuais de editor, jogo, controles, console, terminal e pacotes
  continuam passando, adaptados às telas novas.

Visual: capturas das telas em claro e escuro, no Android 7 e no 16.

A documentação (`android/README.md` e a parte de `storage` da SPEC) muda junto.

## Livre para quem construir

Divisão das classes, tipo de lista e de árvore, ícones, animações, textos
exatos, formato em que as abas abertas são lembradas e a versão da biblioteca.
