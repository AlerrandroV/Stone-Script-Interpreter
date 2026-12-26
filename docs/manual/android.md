# Android

<!-- arte: android 7 -->

## O app MindStone

O app cria jogos inteiros no celular: projetos, editor, versões, GitHub e o
próprio APK. Veja [Criar jogos no celular](ide-android.md). Funciona no Android
7.0 ou mais novo.

O jogo é controlado por teclado físico, controle, mouse ou
[toque](mouse-e-toque.md#toque). O app não desenha botões: cada script decide
o que o toque faz. `config.orientation` escolhe entre retrato e paisagem.

Tocar num [campo de texto](interface.md#listas-abas-e-campos) da `ui` abre o
teclado do celular, e o jogo encolhe para caber acima dele. Voltar fecha o
teclado; de novo, sai do jogo.

## Gerar um APK no computador

Pelo celular, use [Gerar jogo](ide-android.md#gerar-o-jogo). No computador, com o APK do MindStone como base:

```sh
mindstone build jogo.ss --name "Meu Jogo" --runtime mindstone-android.apk
adb install jogo.apk
```

Não precisa do SDK do Android nem de Java. O app abre direto no jogo.

### Assinatura

Sem `--key`, o APK é assinado com uma chave criada no primeiro uso, em
`~/.local/share/mindstone/android-key.pem` (no Windows,
`%LOCALAPPDATA%\mindstone\`).

> [!WARNING]
> Guarde uma cópia da chave. O Android só aceita uma atualização assinada com a
> mesma chave da versão instalada.

Para usar a sua, converta para PEM sem senha. Só chaves RSA:

```sh
openssl pkcs12 -in chave.p12 -nodes -out chave.pem
mindstone build jogo.ss --runtime mindstone.apk --key chave.pem
```

### Identificador e versão

- `--package com.seunome.jogo` escolhe o identificador. Outro identificador é
  outro app.
- `--version-code N` precisa ser maior a cada atualização.
- `--version-name 1.2` é a versão que o usuário vê.
- `--icon icone.png` é o ícone, um PNG quadrado.

A Play Store exige o formato AAB, que o `mindstone` não gera.

## O que muda no Android

- `sys.os` é `"Android"` e `sys.isMobile` é `true`.
- [`config.fit`](configuracao.md#ocupar-a-tela-toda) ainda não funciona.
- Ao perder o foco, o app solta todas as teclas e dedos.

Mais sobre o app, como compilar e assinar:
[android/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/android/README.md).
