# Android

<!-- arte: android 7 -->

## The MindStone app

The app creates whole games on a phone: projects, editor, versions, GitHub and
the APK itself. See [Making games on a phone](ide-android.md). It works on
Android 7.0 or newer.

The game is controlled with a physical keyboard, a gamepad, a mouse or
[touch](mouse-e-toque.md#touch). The app draws no buttons: each script decides
what a touch does. `config.orientation` chooses between portrait and landscape.

Touching a [text field](interface.md#lists-tabs-and-fields) of `ui` opens the
phone's keyboard, and the game shrinks to fit above it. Back closes the keyboard;
again, it leaves the game.

## Building an APK on a computer

On a phone, use [Gerar jogo](ide-android.md#building-the-game). On a computer, with MindStone's APK as the base:

```sh
mindstone build game.ss --name "My Game" --runtime mindstone-android.apk
adb install game.apk
```

It needs neither the Android SDK nor Java. The app opens straight into the game.

### Signature

Without `--key`, the APK is signed with a key created at the first use, in
`~/.local/share/mindstone/android-key.pem` (on Windows,
`%LOCALAPPDATA%\mindstone\`).

> [!WARNING]
> Keep a copy of the key. Android only accepts an update signed with the same key
> as the installed version.

To use your own, convert it to PEM without a password. RSA keys only:

```sh
openssl pkcs12 -in key.p12 -nodes -out key.pem
mindstone build game.ss --runtime mindstone.apk --key key.pem
```

### Identifier and version

- `--package com.yourname.game` chooses the identifier. Another identifier is
  another app.
- `--version-code N` must be larger at each update.
- `--version-name 1.2` is the version the user sees.
- `--icon icon.png` is the icon, a square PNG.

The Play Store requires the AAB format, which `mindstone` does not build.

## What changes on Android

- `sys.os` is `"Android"` and `sys.isMobile` is `true`.
- [`config.fit`](configuracao.md#filling-the-screen) does not work yet.
- When it loses the focus, the app releases every key and finger.

More about the app, how to build it and sign it:
[android/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/android/README.md).
