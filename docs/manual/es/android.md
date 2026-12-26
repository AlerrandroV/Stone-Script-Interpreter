# Android

<!-- arte: android 7 -->

## La app MindStone

La app crea juegos enteros en el móvil: proyectos, editor, versiones, GitHub y el
propio APK. Mira [Crear juegos en el móvil](ide-android.md). Funciona en Android
7.0 o más nuevo.

El juego se controla con teclado físico, mando, ratón o
[toque](mouse-e-toque.md#toque). La app no dibuja botones: cada script decide qué
hace un toque. `config.orientation` elige entre vertical y horizontal.

Tocar un [campo de texto](interface.md#listas-pestañas-y-campos) de `ui` abre el
teclado del móvil, y el juego encoge para caber encima. Atrás cierra el teclado;
otra vez, sale del juego.

## Generar un APK en el ordenador

En el móvil, usa [Gerar jogo](ide-android.md#generar-el-juego). En el ordenador, con el APK de MindStone como base:

```sh
mindstone build juego.ss --name "Mi Juego" --runtime mindstone-android.apk
adb install juego.apk
```

No necesita el Android SDK ni Java. La app se abre directamente en el juego.

### Firma

Sin `--key`, el APK se firma con una clave creada en el primer uso, en
`~/.local/share/mindstone/android-key.pem` (en Windows,
`%LOCALAPPDATA%\mindstone\`).

> [!WARNING]
> Guarda una copia de la clave. Android solo acepta una actualización firmada con
> la misma clave que la versión instalada.

Para usar la tuya, conviértela a PEM sin contraseña. Solo claves RSA:

```sh
openssl pkcs12 -in clave.p12 -nodes -out clave.pem
mindstone build juego.ss --runtime mindstone.apk --key clave.pem
```

### Identificador y versión

- `--package com.tunombre.juego` elige el identificador. Otro identificador es
  otra app.
- `--version-code N` tiene que ser mayor en cada actualización.
- `--version-name 1.2` es la versión que ve el usuario.
- `--icon icono.png` es el icono, un PNG cuadrado.

La Play Store exige el formato AAB, que `mindstone` no genera.

## Qué cambia en Android

- `sys.os` es `"Android"` y `sys.isMobile` es `true`.
- [`config.fit`](configuracao.md#llenar-la-pantalla) todavía no funciona.
- Al perder el foco, la app suelta todas las teclas y todos los dedos.

Más sobre la app, cómo compilarla y firmarla:
[android/README.md](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/android/README.md).
