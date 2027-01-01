# Limitations

## From the original game

`mindstone` runs the language, not Stone Story. These do not exist here:

- the state of combat: `hp`, `foe`, `item`, `harvest`, `pickup`…
- `music`, `ambient`, `te`, `event` and `BigNumber`;
- the functions of `key`, such as `key.Bind`.

The commands `equip`, `loadout`, `activate`, `brew`, `play`, `disable` and
`enable` are accepted and ignored.

## Only in mindstone

These do not work inside the game: `config`, `keyboard`, `gamepad`, `touch`,
`mouse`, `lua`, `file`, `web`, `audio`, `sys.args`, `sys.Copy`,
`sys.ReadLine` and the `math` functions of the [Math for games](matematica.md) page. `ui` exists in both, but the components
and properties marked with ◆ in the [ui reference](referencia-ui.md) belong to
`mindstone` only.

## Known ones

- A game inside a [stage](animacao.md#stages-uiaddstage) has no sound.
- Error messages are in English.
- In Linux and macOS terminals without kitty's protocol, the moment a key is
  released is [estimated](teclado.md#releasing-keys-in-the-terminal).
- `string.ToUpper` and `string.ToLower` do not change accented letters.
- `config.fit` does not work in the Android app.
- The manual's site is drawn on a canvas: screen readers and search engines do
  not read it. Use the version in
  [Markdown](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## Questions about the language

The game's manual does not explain some cases, such as the division of negative
numbers. The project's choices are in section 12 of the
[specification](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md).
