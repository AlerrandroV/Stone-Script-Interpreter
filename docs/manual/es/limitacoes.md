# Limitaciones

## Del juego original

`mindstone` ejecuta el lenguaje, no Stone Story. Aquí no existen:

- el estado del combate: `hp`, `foe`, `item`, `harvest`, `pickup`…
- `music`, `ambient`, `te`, `event` y `BigNumber`;
- las funciones de `key`, como `key.Bind`.

Los comandos `equip`, `loadout`, `activate`, `brew`, `play`, `disable` y `enable`
se aceptan y se ignoran.

## Solo en mindstone

No funcionan dentro del juego: `config`, `keyboard`, `gamepad`, `touch`, `mouse`,
`lua`, `file`, `web`, `audio`, `sys.args`, `sys.Copy`, `sys.ReadLine`
y las funciones de `math` de la página [Matemáticas para juegos](matematica.md). `ui` existe en los dos, pero los
componentes y propiedades marcados con ◆ en la
[referencia de ui](referencia-ui.md) son solo de `mindstone`.

## Conocidas

- Un juego dentro de un [escenario](animacao.md#escenarios-uiaddstage) no tiene
  sonido.
- Los mensajes de error están en inglés.
- En las terminales de Linux y macOS sin el protocolo de kitty, el momento de
  soltar una tecla se [estima](teclado.md#soltar-teclas-en-la-terminal).
- `string.ToUpper` y `string.ToLower` no cambian las letras con acento.
- `config.fit` no funciona en la app de Android.
- El sitio del manual se dibuja en un canvas: los lectores de pantalla y los
  buscadores no lo leen. Usa la versión en
  [Markdown](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## Dudas sobre el lenguaje

El manual del juego no explica algunos casos, como la división de números
negativos. Las elecciones del proyecto están en la sección 12 de la
[especificación](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md).
