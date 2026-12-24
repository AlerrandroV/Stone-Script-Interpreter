# Como um script roda

<!-- arte: frames 7 -->

Um script de StoneScript roda **inteiro, de cima para baixo, uma vez por
frame**. Não existe laço principal para escrever: o `mindstone` repete o
arquivo 30 vezes por segundo (ou o que [`config.fps`](configuracao.md#config)
mandar) e mostra o resultado.

A cada frame:

1. a tela é apagada;
2. teclado, mouse e toques são lidos;
3. o script roda do começo ao fim;
4. o que ele desenhou aparece.

## O que fica entre os frames

As variáveis continuam. `var` só atribui o valor inicial na **primeira vez**
que a linha roda:

```stonescript rodar 40x3
var contador = 0
contador++
>`1,1,Este script já rodou @contador@ vezes
```

Sem essa regra, `contador` voltaria a zero a cada frame.

> [!WARNING]
> A regra vale também dentro de um `for` ou de um `?` fora de função:
> `var soma = 0` ali zera só uma vez. Para zerar a cada frame, declare numa
> linha e atribua em outra. Dentro de uma [função](funcoes.md), o `var` começa
> de novo a cada chamada.

```stonescript rodar 40x3
var soma
soma = 0
for i = 1..4
  soma = soma + i
>`1,1,A soma é sempre @soma@
```

## Rodar algo uma vez só

`loc.begin` é verdadeiro só no primeiro frame. É o lugar de preparar o jogo:

```stonescript rodar 40x3
var estrelas = []
?loc.begin
  for i = 1..12
    estrelas.Add([rng % 40, rng % 3])
for e : estrelas
  >`@e[0]@,@e[1]@,#ffd75f,*
```

## Medir o tempo

`time` conta os frames desde o início. Com `%`, dá para agir de tempos em
tempos:

```stonescript rodar 40x3
?time % 30 < 15
  >`1,1,#red,● GRAVANDO
```

A 30 frames por segundo, `time / 30` são os segundos passados.

Uma variável guarda o valor daquele frame. A diferença mede quanto tempo
passou desde então:

```stonescript rodar 40x3
var inicio = 0
?time - inicio >= 60
  inicio = time
>`1,1,Recomeça a cada 60 frames: @time - inicio@
```

## Fim

`loc.Leave()` encerra o jogo. Esc também sai, menos no navegador, onde o
script recebe a tecla.
