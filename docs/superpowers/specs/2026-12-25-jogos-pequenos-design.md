# Jogos Android com menos de 1 MB: desenho

Pedido em 25/12/2026; passa na frente do GitHub, da interface (`ui`) e da rede
(`http`).

## Por quê

O Cripta, feito só de StoneScript, vira um app de 9,7 MB. O usuário espera menos
de 1 MB e pediu para analisar se a escolha do que vai junto deve ser automática
ou feita no `project.cfg`.

O jogo pesa porque é uma cópia do app MindStone inteiro com o script dentro:

| Parte | Hoje | Protótipo |
|---|---|---|
| Motor em C++ | 7,9 MB (4 processadores, sem compressão) | 0,74 MB (2 processadores, comprimido, sem Lua) |
| Telas da IDE, Material 3 e recursos | 1,6 MB | 0,02 MB |
| Script | 0,03 MB | 0,01 MB |
| **App** | **9,7 MB** | **0,79 MB** (1,13 MB com Lua) |

O protótipo mediu só o tamanho: nunca rodou num celular.

## Caminhos considerados

1. **Automático (escolhido).** O gerador já lê todos os scripts e sabe se algum
   usa `lua`. Nada para lembrar, nada para errar.
2. **Manual, no `project.cfg`.** Um recurso esquecido quebra o jogo só no
   celular de quem instalou.
3. **Automático, com tudo ajustável.** Mais opções do que alguém precisa. Fica
   uma só, `processors`, porque é a única escolha que o gerador não pode fazer:
   depende de para quem é o jogo.

## O que entra

### Um app só de jogo
Um módulo novo, `android/game`, gera um APK pequeno (a **base**): a tela do jogo,
sua entrada e seu som, sem Material, sem telas da IDE, e dois motores por
processador, sem Lua e com Lua. Nenhum dos dois leva o gerador, os pacotes nem o
console. O código do jogo é o mesmo que a IDE usa para **Rodar**: fica numa
pasta comum aos dois apps, sem cópias.

A base vai dentro do app MindStone, em `assets/mindstone-game.apk`. Por isso o
celular continua gerando jogos sem internet, e no PC o `--runtime mindstone.apk`
de sempre continua valendo.

### O que o gerador escolhe
- **Lua:** entra se a palavra `lua`, em maiúsculas ou minúsculas, aparecer em
  algum script do jogo, dos módulos ou dos pacotes, fora de linhas que começam
  com `//`. Na dúvida, entra: Lua a mais custa 0,3 MB, Lua a menos quebra o jogo.
- **Processadores:** `processors` no `project.cfg`. Sem a linha, `arm64, arm`:
  celulares de 64 e de 32 bits. `processors = arm64` faz um jogo de cerca de
  0,45 MB que não instala em celulares de 32 bits. Um nome desconhecido é erro,
  com os nomes válidos na mensagem.
- **Áudio e matemática avançada:** sempre. Os dois juntos pesam 0,1 MB.

### O que se vê
A tela **Gerar jogo** mostra, depois do tamanho, se Lua entrou e por quê:

```
Cripta-1.0.apk · 0,81 MB
Sem Lua: nenhum script usa. Para celulares de 64 e 32 bits.
```

```
Mapa-1.0.apk · 1,15 MB
Com Lua: usada em mapas/mapa.ss, linha 3. Para celulares de 64 e 32 bits.
```

No terminal, `mindstone build` diz o mesmo. Se o jogo não serve para o
processador do próprio celular, **Instalar** explica isso em vez de deixar o
Android só dizer "App não instalado".

## O que não pode mudar
- **Atualizar um jogo já instalado.** Continuam iguais o pacote, a chave, o nome
  da tela que o Android abre (`…MainActivity`) e o lugar dos dados salvos
  (`files/storage`). O ícone na tela inicial fica onde está.
- **A velocidade.** O motor continua em `-O2`; compilar tudo para tamanho deixou
  o Cripta 1,8 vez mais lento no PC.
- minSdk 24, targetSdk 36, permissões (nenhuma do Android), e o backup dos dados
  do jogo.
- O app MindStone, seu ID e sua assinatura.

## Limites
- Cripta gerado pelo app de release: menos de 1.000.000 bytes. O CI confere.
- Jogo com Lua: até 1.200.000 bytes.
- O app MindStone cresce até 2,2 MB (hoje tem 13.602.023 bytes).
- Instalado, o jogo ocupa mais que o arquivo: o Android descompacta o motor.

## Fora
- Jogos para PC e web, que não levam a IDE.
- Jogos em x86 no app de release. O app de teste (debug) leva `x86_64`, porque
  os emuladores do CI precisam.
- Tirar áudio ou matemática; diminuir o próprio app MindStone.
- APKs antigos do MindStone como `--runtime` continuam gerando jogos do jeito
  antigo, grandes.

## Decisões deixadas para quem constrói
Como dividir os arquivos, desde que o código do jogo não seja copiado, e quais
partes frias do motor compilar para tamanho, desde que o Cripta não fique mais
lento.
