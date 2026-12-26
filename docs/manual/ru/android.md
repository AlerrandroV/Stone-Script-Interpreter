# Android

<!-- arte: android 7 -->

## Приложение MindStone

Приложение создаёт целые игры на телефоне: проекты, редактор, версии, GitHub и сам
APK. Смотрите [Игры прямо на телефоне](ide-android.md). Работает на Android 7.0 и
новее.

Игрой управляют с физической клавиатуры, геймпада, мышью или
[касаниями](mouse-e-toque.md#касания). Приложение не рисует кнопок: каждый скрипт
сам решает, что делает касание. `config.orientation` выбирает вертикальный или
горизонтальный экран.

Касание [текстового поля](interface.md#списки-вкладки-и-поля) `ui` открывает
клавиатуру телефона, и игра сжимается, чтобы поместиться над ней. «Назад» закрывает
клавиатуру, а ещё раз — выходит из игры.

## Сборка APK на компьютере

На телефоне используйте [Gerar jogo](ide-android.md#сборка-игры). На компьютере основой служит APK MindStone:

```sh
mindstone build game.ss --name "Моя игра" --runtime mindstone-android.apk
adb install game.apk
```

Ни Android SDK, ни Java не нужны. Приложение открывается сразу в игре.

### Подпись

Без `--key` APK подписывается ключом, который создаётся при первом использовании, в
`~/.local/share/mindstone/android-key.pem` (в Windows —
`%LOCALAPPDATA%\mindstone\`).

> [!WARNING]
> Храните копию ключа. Android принимает обновление, только если оно подписано тем
> же ключом, что и установленная версия.

Чтобы использовать свой ключ, преобразуйте его в PEM без пароля. Только ключи RSA:

```sh
openssl pkcs12 -in key.p12 -nodes -out key.pem
mindstone build game.ss --runtime mindstone.apk --key key.pem
```

### Идентификатор и версия

- `--package com.yourname.game` выбирает идентификатор. Другой идентификатор — это
  другое приложение.
- `--version-code N` должен расти с каждым обновлением.
- `--version-name 1.2` — версия, которую видит пользователь.
- `--icon icon.png` — значок, квадратный PNG.

Play Store требует формат AAB, который `mindstone` не собирает.

## Чем отличается Android

- `sys.os` равно `"Android"`, а `sys.isMobile` — `true`.
- [`config.fit`](configuracao.md#на-весь-экран) пока не работает.
- Теряя фокус, приложение отпускает все клавиши и пальцы.

Подробнее о приложении, его сборке и подписи:
[android/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/android/README.md).
