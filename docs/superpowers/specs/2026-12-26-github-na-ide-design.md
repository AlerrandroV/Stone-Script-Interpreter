# GitHub na IDE (etapa 4 do IDE Android)

Desenho aprovado na conversa em 26/12/2026, com entrada por código usando um
OAuth App. "**(decisão do Claude)**" marca o que foi definido depois, ao
escrever este documento.

## Intenção

Levar um projeto do celular ao GitHub e de volta, para ter uma cópia segura e
continuar o mesmo jogo no PC ou em outro celular, sem sair do app.

## Objetivos

1. Entrar no GitHub sem digitar senha no app.
2. Publicar um projeto num repositório novo, privado por padrão.
3. Enviar as versões salvas e receber as que vieram de outro lugar.
4. Baixar um repositório como projeto.

**Fora:** ramos, pull requests, issues, outros sites, SSH, apagar repositórios,
Git LFS, ligar um projeto a um repositório que já tem versões (nesse caso,
baixa-se o repositório).

**Seria um fracasso:** perder trabalho ao receber; apagar versões do GitHub; o
acesso à conta sair do celular ou ir para outro site; publicar sem querer.

## Abordagens

| Entrada | Prós e contras |
|---|---|
| **Código, com OAuth App** (escolhida) | Simples no celular e cria repositórios. A permissão (`repo`) vale para todos os repositórios da pessoa. |
| Código, com GitHub App | Permissão por repositório, mas mais passos e sem confirmação de que cria repositórios. |
| Colar um token | Sem cadastro, mas ruim no celular e fácil de vazar. |

| Conexão | Prós e contras |
|---|---|
| **HTTPS do Android, por um transporte próprio da libgit2** (escolhida) | Certificados e proxy do sistema, nenhuma biblioteca nova. |
| libgit2 com OpenSSL ou mbedTLS | Mais megabytes e certificados para manter. |

## Entrar

- O app pede um código ao GitHub, mostra-o com "Copiar" e abre
  `https://github.com/login/device`. Enquanto isso, pergunta ao GitHub no ritmo
  que ele manda. Cancelar, código vencido e recusa têm mensagens próprias.
- Permissão pedida: `repo` e `offline_access`. O acesso pode vencer em 8 horas;
  o app o renova sozinho e só pede para entrar de novo se a renovação falhar.
- O app usa só o Client ID, que é público. Não existe Client secret no app nem
  no repositório. Uma compilação sem Client ID explica que não tem GitHub.
- "Sair" apaga o acesso do celular e mostra onde revogá-lo no site.

## Versões: a parte do GitHub

```
 ←  Versões: Cripta                ⋮
 GitHub: ana/cripta · privado
 2 versões para enviar · 1 para receber
      [ Receber ]   [ Enviar ]
```

- **Publicar** (projeto com ao menos uma versão): nome sugerido do projeto,
  "Privado" marcado. Avisa que vão o histórico inteiro, nome e e-mail, e
  oferece o e-mail anônimo do GitHub para as **próximas** versões; as antigas
  não são reescritas. Se a criação der certo e o envio falhar, o repositório
  fica ligado ao projeto e "Enviar" tenta de novo. **(decisão do Claude)**
- **Enviar:** confere antes o que há no GitHub. Se houver versão nova lá, pede
  para receber primeiro. Nunca força.
- **Receber:** o que não foi salvo vira antes a versão "Antes de receber".
  - Só o GitHub andou: os arquivos ficam como lá, sem versão extra.
  - Os dois andaram: o app junta, inclusive linhas diferentes do mesmo arquivo,
    e salva "Junta com o GitHub". Nada muda na pasta até tudo estar pronto.
  - O mesmo trecho mudou, ou um lado apagou o que o outro mudou: uma lista
    pede, por arquivo, "a deste celular" ou "a do GitHub", e mostra a
    diferença. Sem todas as escolhas, nada muda. As duas continuam no histórico.
- Ao abrir a tela, o app confere o GitHub em silêncio; sem internet, mostra a
  última conferência. **(decisão do Claude)**
- Toda operação de rede mostra andamento e pode ser cancelada.
- **Desligar do GitHub**, no menu, só esquece o endereço. **(decisão do Claude)**

## Baixar

"Baixar do GitHub", ao lado de importar: a lista dos repositórios da pessoa, com
busca, ou um link. Um repositório público não exige entrar. Vale o ramo
principal do repositório, com o nome que tiver. Limites iguais aos do zip:
5.000 arquivos e 200 MB, contados durante o download. O projeto só aparece
quando está completo. **(decisão do Claude)**

## Identidade do jogo

Ao receber, `package` continua o deste celular e `version_code` fica o maior
dos dois, para o jogo instalado sempre atualizar.

## Terminal

`git push`, `git pull` e `git clone LINK`. Com escolhas a fazer, `git pull` não
muda nada e manda abrir Versões.

## Segurança

- O acesso fica em `files/github/`, cifrado com uma chave do Android Keystore
  que não sai do aparelho, e fora de backup, troca de celular, zip e jogos.
- Ele só é enviado por HTTPS a `github.com` e `api.github.com`, com o nome
  exato. Um projeto importado pode ter qualquer endereço em `.git/config`:
  outro site é recusado, e um redirecionamento para fora também.
- Acesso, códigos, nome e e-mail nunca vão para log, mensagem ou exceção.
- O que chega passa pelas mesmas travas do git local: nada fora da pasta, sem
  atalhos, sem hooks nem filtros.

## Limites

- Android 7 ou mais novo; textos em português; assinatura e identificador
  iguais. Nenhuma dependência nova no app, e no máximo 0,3 MB a mais.
- Os jogos gerados e o programa de PC não mudam.
- Os testes usam o `git` de verdade no PC e um GitHub de mentira no emulador.
  Só a pessoa pode testar com a conta dela.
