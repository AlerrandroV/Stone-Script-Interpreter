# Git local (etapa 3 do IDE Android)

Desenho aprovado na conversa em 24/12/2026, com libgit2 e sem ramos.
"**(decisão do Claude)**" marca o que foi definido depois, ao escrever este
documento.

## Intenção

Experimentar no jogo sem medo de perdê-lo, sem PC nem internet, e deixar a
base pronta para o GitHub (etapa 4).

## Objetivos

1. Guardar versões de um projeto no próprio celular, num repositório git comum.
2. Ver o que mudou, por arquivo e por versão.
3. Desfazer um arquivo ou voltar o projeto inteiro, sem apagar nada do histórico.

**Fora:** ramos, juntar versões, enviar e baixar (etapa 4), reescrever o
histórico, git no programa de PC (lá já existe o git).

**Seria um fracasso:** perder trabalho ao voltar ou desfazer; um projeto vindo
de fora ler ou gravar fora da própria pasta; um jogo deixar de atualizar porque
o projeto voltou no tempo; os jogos gerados ficarem maiores.

## Abordagens

| Abordagem | Prós e contras |
|---|---|
| **libgit2** (escolhida) | Madura, em C, serve para a etapa 4 e fica num arquivo separado. Cerca de 0,9 MB por tipo de processador: uns 3,5 MB a mais no APK do MindStone, hoje com 9,9 MB. |
| JGit | Feita para computador; risco no Android 7 e difícil de tirar dos jogos. |
| Git próprio | Mais leve, mas um erro custaria o trabalho da pessoa. |

## Tela "Versões"

Aberta pelo menu ⋮ do projeto e pela lista de projetos.

```
 ←  Versões: Cripta
 3 arquivos mudaram
 [✓] main.ss        mudou
 [✓] sons/Passos.ss novo
 [✓] mapa.lua       apagado
 O que você fez?  [Novo inimigo   ]
          [ Salvar versão ]
 Histórico
 Fase 2 pronta          · ontem
 Primeira versão        · seg
```

- **Começo:** um projeto não tem histórico até a pessoa tocar em "Começar a
  guardar versões". Na primeira vez, o app pede nome e e-mail, guarda-os para
  todos os projetos e avisa que ficam gravados em cada versão, visíveis para
  quem receber o histórico. Dá para mudá-los no menu da tela.
- **Salvar versão:** leva só os arquivos marcados; todos começam marcados. O
  texto é obrigatório.
- **Mudanças:** tocar num arquivo mostra as linhas que entraram (+) e saíram
  (−). "Desfazer mudanças" volta só aquele arquivo; num arquivo novo, apaga-o.
  Sempre pede confirmação, porque isso não fica no histórico.
- **Histórico:** a mais nova primeiro, de 50 em 50. Tocar mostra autor, data,
  texto e arquivos daquela versão.
- **Voltar para esta versão:** pede confirmação. Se houver mudanças, salva
  antes uma versão "Antes de voltar". Depois deixa os arquivos como eram e
  salva "Volta para: TEXTO". Nada sai do histórico.
- Arquivo que não é texto, ou com mais de 1 MB, mostra só que mudou. Uma
  mudança de mais de 5.000 linhas mostra as primeiras. **(decisão do Claude)**

## O que entra numa versão

- Tudo na pasta do projeto, inclusive `packages/`. Dados salvos, resultados e
  chave já ficam fora dela.
- Um `.gitignore`, se existir, é respeitado; o app não cria nenhum. O que ele
  ignora também não é tocado ao voltar. **(decisão do Claude)**
- Atalhos (`ln -s`) não entram, como já não entram no zip. Pastas vazias também
  não, porque o git não as guarda. **(decisão do Claude)**
- Uma pasta com outro repositório dentro impede salvar, com uma mensagem que
  diz qual é: o git guardaria só uma referência, sem os arquivos.
  **(decisão do Claude)**

## Identidade do jogo

Voltar ou desfazer nunca muda `package` nem `version_code` de `project.cfg`:
ficam os atuais. O resto do arquivo volta com a versão.

## Zip, duplicar e projetos de fora

- **Exportar** pergunta "Incluir o histórico", marcado, e lembra que ele leva
  nome, e-mail e versões antigas. Sem ele, `.git` fica fora do zip.
- **Importar** aceita o histórico. Os arquivos de `.git` têm limite próprio de
  50.000, para que um histórico longo não esbarre nos 5.000 do projeto; os
  200 MB continuam valendo para tudo. **(decisão do Claude)**
- **Duplicar** leva o histórico. **(decisão do Claude)**
- O repositório de um projeto fica sempre em `PROJETO/.git`, uma pasta de
  verdade, e só mexe na pasta do projeto. Configuração que aponte para outro
  lugar é ignorada ou recusada. O app não executa hooks nem filtros externos.
- Um repositório vindo do PC sem ramo atual, ou no meio de uma junção, abre só
  para leitura, com uma mensagem. **(decisão do Claude)**

## Terminal

`git status`, `git diff [ARQUIVO]`, `git log`, `git commit -m "TEXTO"` (leva
tudo) e `git restore ARQUIVO`. Outro comando mostra essa lista. Como o
`mindstone`, não funciona com `|` nem `>`.

## Limites

- As restrições das etapas anteriores continuam: Android 7 ou mais novo,
  textos em português, assinatura e identificador iguais. Dependência nova, só
  a libgit2.
- Os jogos gerados não levam a biblioteca. O programa de PC não muda.
- Tudo fora da thread principal, e nunca ao mesmo tempo que um build.
- App fechado no meio: o histórico continua inteiro e a operação seguinte
  funciona.
- A licença da libgit2 vai no app. Ela é GPL 2 com uma exceção que permite
  usá-la em programas de qualquer licença; o README aponta a versão exata do
  código.
- Depois de voltar para antes de um script ser renomeado, o progresso salvo
  **nos testes do IDE** pode não acompanhar; o dos jogos gerados acompanha.
  **(decisão do Claude)**

## Testes

- Motor, no PC: cada operação, conferida com o `git` de verdade (`fsck`,
  `status`, `log`); repositórios hostis; trava esquecida.
- JVM: nome e e-mail, zip com e sem histórico.
- Emuladores (Android 7, 11 e 16): salvar, desfazer, voltar, terminal, e um
  jogo gerado depois de voltar atualizando o anterior com os dados.
- Tamanho: o APK do MindStone cresce até 4 MB e o de um jogo não cresce.
