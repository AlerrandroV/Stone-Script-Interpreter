# Textos e ASCII

## Textos

Textos ficam entre aspas. `+` junta, e `@…@` põe um valor dentro de um
[print](desenho.md#prints):

```stonescript rodar 40x4
var nome = "Ana"
var frase = "Olá, " + nome + "!"
>`1,1,@frase@ (@string.Size(frase)@ letras)
```

Posições começam em 0 e contam letras, não bytes: `string.Size("maçã")` é 4.

| Preciso de | Uso |
|---|---|
| um pedaço | `string.Sub(s, 2, 3)`: 3 letras a partir da posição 2 |
| procurar | `string.IndexOf(s, "x")`: a posição, ou `-1` |
| separar | `string.Split("a,b", ",")`: `[a, b]` |
| juntar | `string.Join("-", [1, 2])`: `"1-2"` |
| comparar exato | `string.Equals(a, b)` |
| quebrar em linhas | `string.Break(s, 20)` |

Todas estão em [Funções nativas](funcoes-nativas.md#string).

## Aspas e quebras de linha

Dentro das aspas não há códigos de escape: `\"` não funciona. Nos prints e nos
textos da `ui`, os dois caracteres `\n` quebram a linha na hora de desenhar.

Para guardar aspas ou uma quebra de verdade numa variável, use um bloco
`ascii`:

```stonescript rodar 40x4
var ASPAS = ascii
"
asciiend
>`1,1,Ela disse @ASPAS@oi@ASPAS@.
```

## Blocos ascii

Entre `ascii` e `asciiend`, tudo é texto, com espaços e linhas:

```stonescript rodar 40x7
var gato = ascii
 /\_/\
( o.o )
 > ^ <
asciiend
>`@time / 4 % 40@,2,#ffd75f,@gato@
```

`#` dentro do desenho é **transparente**: deixa ver o que está atrás. Um espaço
apaga o que está atrás.

Várias figuras numa lista usam `^` para continuar a linha:

```stonescript rodar 40x5
var quadros = [ascii
 o
/|\
/ \
asciiend
^, ascii
\o/
 |
/ \
asciiend
^]
>`4,1,@quadros[time / 10 % 2]@
```

Para animações maiores, veja [Animação e palcos](animacao.md).
