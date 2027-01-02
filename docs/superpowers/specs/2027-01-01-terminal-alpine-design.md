# Terminal com Alpine Linux

Pedido: "eu queria que o terminal fosse baseado em alguma distro Linux leve e
funcional, como Alpine". Aprovado com o `proot` e as bibliotecas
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

## Mudança de 1º de janeiro: o Linux já vem instalado

A primeira versão baixava o Alpine com `mindstone linux`, num terminal linha a linha.
O pedido era outro: "que o próprio terminal fosse um ambiente Linux de verdade, que já
viesse pré-instalado". As duas etapas viraram uma.

- A base do Alpine vai no APK, para os quatro tipos de processador: cerca de 15 MB a
  mais. Ela é descompactada em `files/linux/alpine` quando o terminal abre pela primeira
  vez, sem internet.
- O terminal abre nela, num pseudo-terminal, com a tela do Termux: cores, Tab, Ctrl+C e
  programas de tela cheia. Cada projeto tem a própria sessão.
- Não há comando para ligar ou desligar. No menu ⋮ ficam **Terminal simples, sem o Linux**
  e **Refazer o Linux**. Se o Linux não abrir, o app passa sozinho para o simples.
- Dentro do Alpine, a pasta pessoal é `/root`. Os projetos aparecem em
  `/root/projects`, os jogos gerados em `/root/builds` e os arquivos do celular
  em `/sdcard`. A chave de assinatura e a conta do GitHub não são mostradas.
- `mindstone` e `git` são um programa pequeno que pede ao app por um soquete local. Assim
  funcionam com `|`, `>` e `&&`. Com o `git` do Alpine instalado, é ele que roda.
- O DNS é o da rede do celular.
- O Alpine não entra no backup do Android.

## Limites

- O `proot` troca os caminhos de cada programa enquanto ele roda: tudo fica
  mais lento que no Termux.
- Não é uma proteção: um programa instalado roda com as permissões do app.
- Uma versão futura do Android pode fechar este caminho.
- Não entra nos jogos gerados.
