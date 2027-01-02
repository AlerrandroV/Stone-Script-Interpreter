# Limitações

## Do jogo original

O `mindstone` roda a linguagem, não o Stone Story. Não existem aqui:

- o estado de combate: `hp`, `foe`, `item`, `harvest`, `pickup`…
- `music`, `ambient`, `te`, `event` e `BigNumber`;
- as funções de `key`, como `key.Bind`.

Os comandos `equip`, `loadout`, `activate`, `brew`, `play`, `disable` e
`enable` são aceitos e ignorados.

## Só do mindstone

Não funcionam dentro do jogo: `config`, `keyboard`, `gamepad`, `touch`,
`mouse`, `lua`, `file`, `web`, `audio`, `sys.args`, `sys.Copy`,
`sys.ReadLine` e as funções de `math` da página [Matemática para jogos](matematica.md). A `ui` existe nos dois, mas os componentes e
propriedades marcados com ◆ na [Referência da ui](referencia-ui.md) são só do
`mindstone`.

## Conhecidas

- Um jogo dentro de um [palco](animacao.md#palcos-uiaddstage) não tem som.
- As mensagens de erro são em inglês.
- Em terminais de Linux e macOS sem o protocolo do kitty, o momento em que uma
  tecla é solta é [estimado](teclado.md#soltar-teclas-no-terminal).
- `string.ToUpper` e `string.ToLower` não mudam letras acentuadas.
- `config.fit` não funciona no app Android.
- O site do manual é desenhado num canvas: leitores de tela e buscadores não o
  leem. Use a versão em
  [Markdown](https://github.com/AlerrandroV/Stone-Script-Interpreter/tree/main/docs/manual).

## Dúvidas sobre a linguagem

O manual do jogo não explica alguns casos, como a divisão de negativos. As
escolhas do projeto estão na seção 12 da
[especificação](https://github.com/AlerrandroV/Stone-Script-Interpreter/blob/main/docs/SPEC.md).
