# StoneScript compilado para bytecode: desenho

Pedido e aprovado em 02/01/2027, antes do Freedoom.

## Por quê

Jogos pesados não cabem no tempo de um quadro. O interpretador percorre a
árvore do código a cada frame, procura cada variável pelo nome e copia valores
com `std::variant`. No mesmo trabalho, o Lua embutido é cerca de 6 vezes mais
rápido.

## Caminhos

| Caminho | A favor | Contra |
|---|---|---|
| **Bytecode interpretado (escolhido)** | funciona em todos os sistemas e no navegador, e os scripts não mudam | menos rápido que código do processador |
| Código do processador (JIT ou AOT) | o mais rápido | um gerador por processador, e o navegador fica de fora |
| Interpretador em assembly | nenhum ganho sozinho | faria o mesmo trabalho, uma versão por processador |

## Como fica

- `parse_source` continua igual: a árvore serve ao compilador, ao `--ast` e às
  mensagens de erro.
- `src/compiler.cpp` transforma cada corpo de script e cada função em `Code`,
  na primeira vez que roda. Parâmetros, `var` de função e variáveis de loop
  viram registradores; variáveis do script, posições numeradas da instância.
- `src/vm.cpp` executa as instruções. Contas entre números não saem dele; o
  resto usa as mesmas funções de antes (`equals`, `arith`, `to_text`).
- `Value` passa de `std::variant` para uma união com etiqueta: copiar um número
  não chama nenhuma função, e um texto é compartilhado em vez de copiado.

## O que não pode mudar

A linguagem: `docs/SPEC.md`, as mensagens de erro e a linha delas. Casos que o
compilador trata em tempo de execução, e não de compilação:

- um `var` que ainda não rodou deixa o nome valer a variável do script, a
  função, o nome global ou o próprio texto (SPEC 2.7);
- o console, o `stone.run` e o Lua criam variáveis e funções depois;
- a variável do loop pode ser mudada pelo corpo (SPEC 8.1).

## Conferência

1. Todos os testes que já existem.
2. Os mesmos scripts no motor antigo e no novo, com a saída comparada: exemplos,
   testes e programas gerados ao acaso.
3. Instruções do processador por quadro, antes e depois.

## Fora

Código do processador, mudanças na linguagem e publicação de versão.

## Resultado

Medido num computador x86-64, motor antigo e novo com a mesma compilação. As
instruções são as do processador, contadas pelo callgrind.

| Programa | Antes | Depois |
|---|---|---|
| 300 mil voltas com conta, lista e chamada de função | 2.553 M, 268 ms | 249 M, 24 ms |
| O mesmo no Lua embutido | 422 M, 34 ms | igual |
| Cripta, por quadro | 24,7 M | 4,0 M |

Comparação dos dois motores: 162 execuções de jogos e testes, com teclas
apertadas, e cerca de 20 mil programas gerados ao acaso, três quadros cada. A
saída, as mensagens de erro e as linhas foram iguais. A comparação achou, antes,
quatro diferenças na ordem de avaliação, corrigidas; três ganharam teste em
`evaluation_order` (`tests/test_interpreter.cpp`).

Uma diferença ficou, por não valer o custo em toda chamada: se um script tem uma
função e uma variável com o mesmo nome `F`, e os argumentos de `F(...)` mudam essa
variável, a chamada usa o valor novo. Antes, usava o velho.

Um jogo Android gerado: Cripta com 936.783 bytes e, com Lua, 1.183.025, dentro
dos limites que o CI confere.
