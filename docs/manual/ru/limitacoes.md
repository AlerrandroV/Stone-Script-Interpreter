# Ограничения

## Из исходной игры

`mindstone` выполняет язык, а не Stone Story. Здесь нет:

- состояния боя: `hp`, `foe`, `item`, `harvest`, `pickup`…
- `music`, `ambient`, `te`, `event` и `BigNumber`;
- функций `key`, таких как `key.Bind`.

Команды `equip`, `loadout`, `activate`, `brew`, `play`, `disable` и `enable`
принимаются и ничего не делают.

## Только в mindstone

Внутри игры не работают: `config`, `keyboard`, `gamepad`, `touch`, `mouse`, `lua`,
`file`, `web`, `audio`, `sys.args`, `sys.Copy`, `sys.ReadLine`
и функции `math` со страницы [Математика для игр](matematica.md). `ui` есть и там и там, но компоненты и свойства,
отмеченные ◆ в [справочнике по ui](referencia-ui.md), есть только в `mindstone`.

## Известные

- У игры внутри [сцены](animacao.md#сцены-uiaddstage) нет звука.
- Сообщения об ошибках — на английском.
- В терминалах Linux и macOS без протокола kitty момент отпускания клавиши
  [оценивается приблизительно](teclado.md#отпускание-клавиш-в-терминале).
- `string.ToUpper` и `string.ToLower` не меняют русские буквы и буквы со знаками.
- `config.fit` не работает в приложении для Android.
- Сайт руководства нарисован на canvas: программы чтения с экрана и поисковые системы
  его не читают. Используйте версию в
  [Markdown](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## Вопросы о языке

Руководство игры не объясняет некоторые случаи, например деление отрицательных
чисел. Решения проекта собраны в разделе 12
[спецификации](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md).
