# Terminal com Alpine Linux

Pedido: "eu queria que o terminal fosse baseado em alguma distro Linux leve e
funcional, como Alpine". Aprovado em duas etapas, com o `proot` e as bibliotecas
de terminal do Termux dentro do app da IDE.

## Caminhos considerados

| Caminho | Resultado |
|---|---|
| Alpine com `proot` | **Escolhido**: 4 MB, `apk` com Python, compiladores e outros, sem root |
| Debian ou Ubuntu com `proot` | O mesmo caminho, com uma base cerca de dez vezes maior |
| Pacotes do Termux | São compilados para a pasta do Termux; teríamos de manter um repositório |
| Programas soltos dentro do app | Cada um é uma compilação nossa; não há gerenciador de pacotes |

## Como o Android permite

Desde o Android 10 um app não executa arquivos da própria pasta de dados. Ele
ainda pode executar os da pasta de bibliotecas, instalada com o app, e mapear
os outros na memória. Por isso o `proot` e o carregador dele vão no APK com
nomes de biblioteca (`libproot.so` e `libproot_loader.so`), e os programas do
Alpine são carregados por eles.

## Etapa 1: Alpine no terminal linha a linha

- `mindstone linux` baixa o Alpine 3.25.1 do site oficial, confere o SHA-256
  gravado no app, instala em `files/linux/alpine` e troca o terminal para ele.
  Depois disso o terminal já abre no Alpine.
- `mindstone linux off` volta ao shell do Android; `mindstone linux remove`
  apaga o Alpine e o que foi instalado nele.
- Dentro do Alpine, a pasta pessoal é `/root`. Os projetos aparecem em
  `/root/projects`, os jogos gerados em `/root/builds` e os arquivos do celular
  em `/sdcard`. A chave de assinatura e a conta do GitHub não são mostradas.
- `mindstone …` continua sendo do app, com os caminhos traduzidos. `git`, `wget`
  e `curl` são os do Alpine, quando existem nele, ou os do app.
- O DNS é o da rede do celular.
- O Alpine não entra no backup do Android.

## Etapa 2: terminal de verdade

Cores, Tab, Ctrl+C e programas de tela cheia, com `terminal-emulator` e
`terminal-view` do Termux (Apache 2.0). Com um terminal de verdade o app não vê
mais cada linha, então o Alpine ganha um comando `mindstone`, que pede ao app.

## Limites

- O `proot` troca os caminhos de cada programa enquanto ele roda: tudo fica
  mais lento que no Termux.
- Não é uma proteção: um programa instalado roda com as permissões do app.
- Uma versão futura do Android pode fechar este caminho.
- Não entra nos jogos gerados.
