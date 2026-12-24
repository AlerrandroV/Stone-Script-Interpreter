# Build no celular (etapa 2 do IDE Android)

Desenho aprovado na conversa em 24/12/2026. "**(decisão do Claude)**" marca o
que foi definido depois, ao escrever este documento.

## Intenção

Terminar um jogo e passá-lo adiante **sem precisar de PC**. Os jogos serão
distribuídos por arquivo ou link, não pela Play Store.

## Objetivos

1. Gerar, dentro do app e sem internet, um **APK assinado** ou uma **página
   web** a partir de um projeto.
2. Instalar o APK no próprio aparelho, compartilhar ou salvar o resultado.
3. Dar ao jogo nome, ícone e versão próprios.
4. Não perder a chave de assinatura ao trocar de celular ou desinstalar.

**Fora:** Play Store (AAB), executáveis de PC, hospedar a página (o link
automático fica para a etapa do GitHub; até lá, a pessoa põe o arquivo num
serviço como itch.io ou Google Drive).

**Seria um fracasso:** gerar um jogo que não abre ou perde módulos sem avisar;
um jogo novo substituir outro no aparelho; a pessoa perder a chave sem ter
sido avisada.

## Abordagens

| Abordagem | Prós e contras |
|---|---|
| **O app instalado é a base do jogo** (escolhida) | Funciona sem internet e reusa o `mindstone build` em C++. O jogo leva junto o código do IDE, cerca de 8 MB. |
| Baixar uma base menor do Release | Jogo menor, mas precisa de internet e de versões casadas. |
| Compilar num servidor | Precisa de servidor e de conta. |

## Tela "Gerar jogo"

Aberta pelo menu ⋮ do projeto e pela lista de projetos.

```
 ←  Gerar jogo: Cripta
 Nome      [Cripta        ]
 Ícone     [▣] Escolher imagem
 Versão    [1.0           ]
 (•) App Android  ( ) Página web
            [ Gerar ]

 ✓ Cripta-1.0.apk · 8 MB
 [Instalar] [Compartilhar] [Salvar]
```

- Usa o arquivo principal do projeto e pergunta qual é, se não houver.
- Antes de gerar, verifica o principal e tudo o que ele importa. Um erro mostra
  arquivo, linha e mensagem; tocar abre o editor ali.
- Um `import` que não foi encontrado aparece como aviso no resultado, sem
  impedir o build.
- A página web não tem "Instalar" nem usa ícone, versão ou chave.
  **(decisão do Claude)**
- O último resultado de cada tipo continua disponível ao voltar para a tela.
  Gerar de novo o substitui só quando dá certo.

## O que fica no projeto

Em `project.cfg`, para acompanhar o zip e o git:

```
main = main.ss
name = Cripta
version = 1.0
version_code = 3
package = io.github.mindstone.game.cripta
icon = icone.png
```

- `package` é definido no primeiro APK e não muda quando o projeto ou o jogo é
  renomeado; senão a atualização viraria outro app. **(decisão do Claude)**
- **Duplicar** um projeto apaga `package` e `version_code` da cópia, para um
  jogo não substituir o outro. Importar um zip os mantém. Se dois projetos
  tiverem o mesmo `package`, a tela avisa antes de gerar.
  **(decisão do Claude)**
- `version_code` sobe 1 a cada APK gerado com sucesso.
- O ícone escolhido vira um PNG quadrado de 432 px (recorte central) em
  `icone.png`, na raiz do projeto.

Os resultados ficam em `files/builds/PROJETO/`, fora do projeto, para não
entrarem no zip.

## O APK do jogo

- A base é o APK do próprio app instalado. O jogo não leva a base da página
  web nem os exemplos.
- **Sem permissões:** o jogo sai sem `INTERNET` e sem
  `REQUEST_INSTALL_PACKAGES`. Isso vale também para `mindstone build` no PC.
- **Ícone:** um só PNG serve para o Android 7 e para os ícones adaptáveis dos
  mais novos. Sem ícone escolhido, fica o do MindStone. O PC ganha
  `--icon imagem.png`.
- O principal pode estar numa pasta, e os pacotes instalados com `-g` entram no
  jogo. As buscas são as mesmas que o jogo usa quando roda no IDE.

## Chave de assinatura

- Uma chave por pessoa, usada em todos os jogos, criada no primeiro APK e
  guardada na área privada do app. O PEM é o mesmo formato do PC.
- Depois do primeiro APK, um aviso pede para salvar uma cópia. Ele volta a cada
  APK até a cópia ser salva.
- A cópia é um arquivo `.p12` com senha de pelo menos 8 caracteres, digitada
  duas vezes. O `openssl` e o `keytool` do PC também o abrem.
- **Restaurar** aceita `.p12`. Se já houver outra chave no app, avisa que jogos
  assinados com ela deixarão de atualizar e pede confirmação.
- A senha não é guardada, não vai para o log e não aparece em mensagens. Sem a
  senha, a cópia não serve; a tela diz isso.
- "Chave de assinatura" fica no menu da tela Gerar jogo e no da lista de
  projetos, porque restaurar é o que se faz num celular novo.

## Instalar, compartilhar e salvar

- **Instalar** abre o instalador do Android, que pede uma vez a autorização
  para o MindStone instalar apps. O Play Protect pode mostrar um aviso, porque
  o jogo não vem da loja; a documentação explica.
- Se já houver no aparelho um jogo com o mesmo `package` e outra assinatura, a
  tela avisa que é preciso desinstalá-lo antes, o que apaga os dados salvos.
- **Compartilhar** e **Salvar** usam as telas do Android.

## Terminal

`mindstone build` na pasta de um projeto gera o APK com os dados de
`project.cfg`; `mindstone build --web` gera a página. Mostra onde ficou o
arquivo. Vale a mesma chave da tela.

## Limites

- As restrições da etapa 1 continuam: Android 7 ou mais novo, textos em
  português, nenhuma dependência nova, assinatura e identificador do MindStone
  iguais.
- A página web acrescenta cerca de 0,5 MB ao app.
- Gerar não bloqueia a tela. Sair da tela não estraga o resultado anterior.

## Testes

- Motor, no PC: permissões removidas, ícone trocado, principal em pasta,
  pacotes globais, APK aceito pelo `apksigner`.
- JVM: `project.cfg`, duplicar, exportar e restaurar a chave, senha errada.
- Emuladores (Android 7, 11 e 16): gerar um jogo **dentro do app**, instalá-lo
  e vê-lo rodar; gerar a versão seguinte e instalá-la por cima, mantendo os
  dados salvos; tela em claro e escuro.
- Web: a página gerada com a base que vai no app abre no Chromium.
