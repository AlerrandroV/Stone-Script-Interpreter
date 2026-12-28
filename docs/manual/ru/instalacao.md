# Установка

<!-- arte: instalar 7 -->

## Скачать

| Система | Файл |
|---|---|
| Android 7 и новее | [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk) |
| Windows 10, 11 | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip) |
| macOS | [Apple Silicon](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-arm64.tar.gz) · [Intel](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-macos-x86_64.tar.gz) |
| Linux | [x86_64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-x86_64.tar.gz) · [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-arm64.tar.gz) · [armv7](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-armv7.tar.gz) · [i386](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-i386.tar.gz) · [riscv64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-riscv64.tar.gz) · [ppc64le](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-ppc64le.tar.gz) · [s390x](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-linux-s390x.tar.gz) |
| Браузер | [mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html) |

Это файлы последней версии. Предыдущие версии и `SHA256SUMS` для проверки лежат в
[Releases](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases).
Программам для Linux нужны glibc 2.35 или новее (2.41 на riscv64 и s390x) и
readline.

## Linux и macOS

```sh
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Скрипт скачивает готовую программу последней версии для вашей системы, сверяет
контрольную сумму и проверяет, что она запускается. Если для вашей машины
программы нет или она не работает, скрипт собирает её из исходного кода. Для
этого нужны компилятор C++17, CMake 3.16 или новее и git.

Всё ставится в `~/.local`, без root:

| Папка | Содержимое |
|---|---|
| `~/.local/bin/mindstone` | программа |
| `~/.local/share/mindstone/examples/` | примеры игр |
| `~/.local/share/doc/mindstone/` | документация |

Если `~/.local/bin` нет в вашем `PATH`, установщик покажет строку, которой не
хватает в `~/.bashrc`.

### Параметры установщика

```sh
./install.sh --prefix /usr/local   # для всех пользователей (через sudo)
./install.sh --version v0.1.0      # определённая версия
./install.sh --from-source         # собрать, даже если есть готовая программа
./install.sh --uninstall           # удалить; данные игр останутся
```

С `curl … | bash` параметры пишутся после `bash -s --`:

```sh
curl -fsSL URL | bash -s -- --prefix /usr/local
```

## Windows

1. Скачайте
   [mindstone-windows-x86_64.zip](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-x86_64.zip)
   (или [arm64](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-windows-arm64.zip)).
2. Распакуйте его куда угодно. Программа — `bin\mindstone.exe`, больше ничего
   устанавливать не нужно.
3. Запустите её в Windows Terminal или в консоли Windows 10 или новее:

```bat
bin\mindstone.exe share\mindstone\examples\cripta.ss
```

## Android

1. Скачайте на телефон
   [mindstone-android.apk](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-android.apk)
   и откройте его.
2. Android попросит разрешить установку приложений из этого источника. Разрешите
   и подтвердите.

В приложении есть редактор, консоль, терминал и примеры игр. Новая версия ставится
поверх старой и сохраняет проекты. Подробнее: [Android](android.md).

## Termux

[Termux](https://termux.dev) это терминал для Android. В нём установщик собирает
mindstone прямо на устройстве, потому что программы для Linux на Android не
работают:

```sh
pkg install cmake clang make git readline
curl -fsSL https://raw.githubusercontent.com/AlerrandroV/Stone-Script-Interpreter/main/install.sh | bash
```

Всё ставится в папку Termux, которая уже есть в `PATH`: просто наберите
`mindstone`. Тесты не запускаются, чтобы установка шла быстрее; их включает
`--tests`.

В Termux игры работают в терминале, без окна, звука и касаний. Для этого
используйте приложение, описанное выше.

## Браузер

Устанавливать ничего не нужно: скачайте
[mindstone-web.html](https://github.com/AlerrandroV/Stone-Script-Interpreter/releases/latest/download/mindstone-web.html),
откройте его и выберите скрипт `.ss` на диске. Подробнее: [Браузер](web.md).

## Сборка из исходного кода

> [!NOTE]
> Это руководство описывает ветку `main`. Всё новое в ней попадает в готовые
> программы со следующей версией. Чтобы попробовать уже сейчас, соберите проект.

```sh
git clone https://github.com/AlerrandroV/Stone-Script-Interpreter
cd Stone-Script-Interpreter
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
./build/mindstone examples/hello.ss
```

Для окна используется SDL3, который CMake скачивает и собирает сам. В Linux ему
нужны системные заголовки, они перечислены на странице
[Участие в проекте](contribuir.md#подготовка). Чтобы собрать без окна, используйте
`cmake -S . -B build -DMINDSTONE_WINDOW=OFF`.

## Что дальше

Сделайте свою [первую игру](primeiro-jogo.md).
