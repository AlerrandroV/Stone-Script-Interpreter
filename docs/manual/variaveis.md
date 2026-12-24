# Variáveis e tipos

<!-- arte: variaveis 7 -->

## Criar e mudar

```stonescript rodar 40x4
var vida = 100
var nome = "Ana"
vida = vida - 1
?vida = 0
  vida = 100
>`1,1,@nome@ tem @vida@ de vida
```

- `var x = valor` cria a variável. O valor inicial vale só na primeira vez
  ([por quê](frames.md#o-que-fica-entre-os-frames)).
- `var x` sozinho começa com `null`.
- `x = valor` muda, e `x++` e `x--` somam e subtraem 1.
- Nomes têm letras sem acento, dígitos e `_`, e diferenciam maiúsculas.

## Tipos

| Tipo | Exemplo | `Type(x)` |
|---|---|---|
| inteiro (32 bits) | `42`, `-7` | `int` |
| número com vírgula | `2.5` | `float` |
| texto | `"oi"` | `string` |
| booleano | `true`, `false` | `bool` |
| vazio | `null` | `null` |
| [lista](listas.md) | `[1, 2, 3]` | `array` |
| [função](funcoes.md) | `NovaPedra` | `function` |
| objeto | `import caixa`, `math` | `object` |

```stonescript rodar 40x4
>`1,1,@Type(3)@ @Type(3.5)@ @Type(oi)@ @Type([])@
```

## Palavras soltas

Uma palavra sem aspas que não é o nome de nada **vale como texto**:

```stonescript rodar 40x3
var cor = azul
>`1,1,A cor é @cor@
```

Isso é prático (`keyboard.Down(left)`), mas esconde erros de digitação: `vdia`
não dá erro, vira o texto `"vdia"`. Se um valor aparecer como o próprio nome na
tela, confira a grafia.

> [!TIP]
> Se depois você criar uma variável chamada `azul`, o `azul` acima passa a ser
> ela. Na dúvida, use aspas.

Cores como `#red` e `#ff8800` também são textos e não precisam de aspas.

## Verdadeiro ou falso

São falsos: `false`, `null`, `0`, `0.0` e o texto vazio `""`. Todo o resto é
verdadeiro, inclusive listas vazias.

## Escopo

| Onde nasce | Onde vale |
|---|---|
| no arquivo | no arquivo inteiro, enquanto o jogo roda |
| dentro de uma função | só naquela chamada |
| no `for` | só dentro do laço |
| dentro de um `?` | o mesmo que fora dele: `?` não cria escopo |

Dentro de uma função, `this.x` é sempre a variável `x` do arquivo, mesmo que
exista um parâmetro `x`.
