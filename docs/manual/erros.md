# Erros

<!-- arte: erros 7 -->

## Erros de sintaxe

São achados antes de o script rodar, com arquivo, linha e coluna:

```texto
jogo.ss:3:8: expected an expression
```

Para só conferir, sem rodar:

```sh
mindstone --check jogo.ss
```

## Erros de execução

Param **o frame atual** na linha do erro. O frame seguinte roda normalmente,
então o jogo continua, mas o que viria depois daquela linha não acontece. A
mensagem aparece na última linha da tela, e a lista completa sai no terminal
quando o jogo termina.

```stonescript rodar 50x4
var lista = [1, 2]
>`1,1,esta linha aparece
var x = lista[7]
>`1,2,esta não
```

## Mensagens comuns

As mensagens são em inglês.

| Mensagem | Causa provável |
|---|---|
| `cannot call 'X' on the text "nome"` | `nome` não existe e virou [texto](variaveis.md#palavras-soltas): confira a grafia ou o `import` |
| `(is 'nome' defined?)` | o mesmo caso |
| `division by zero` | o divisor é 0 em algum frame |
| índice fora da lista | a lista está vazia ou o laço passou do fim |

## Depurar

- Mostre valores na tela com `>@valor@`: prints simples se empilham no canto.
- Rode alguns frames sem abrir a tela, com teclas simuladas:

```sh
mindstone --frames 60 --press 10:down --press 30:primary jogo.ss
```

- `--seed 1` repete sempre os mesmos números aleatórios.
- Teste trechos no [console](console.md).
