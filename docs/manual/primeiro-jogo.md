# Primeiro jogo

Em cinco passos, você faz um jogo em que uma cesta pega pedras que caem.

<!-- arte: frames 7 -->

## 1. Um texto na tela

Crie o arquivo `pedras.ss`:

```stonescript rodar 40x5
>`2,1,#yellow,Olá, pedra!
>`2,3,Frame @time@
```

Rode com `mindstone pedras.ss`. Esc sai.

O script inteiro roda **de novo a cada frame**, 30 vezes por segundo. A linha
que começa com `>` escreve na tela, no formato `` >`coluna,linha,#cor,texto ``.
O que está entre `@` é calculado na hora, e `time` conta os frames.

## 2. Algo que se move

```stonescript rodar 40x5
var x = 0
x = x + 1
?x > 39
  x = 0
>`@x@,2,#cyan,●
```

`var x = 0` vale **só na primeira vez**. Nos outros frames a linha não faz
nada, e `x` guarda o valor que tinha. O `?` abre uma condição, e as linhas
com recuo rodam quando ela é verdadeira.

## 3. O jogador

```stonescript rodar 40x5
var cesta = 18
?keyboard.Down(left)
  cesta--
?keyboard.Down(right)
  cesta++
cesta = math.Clamp(cesta, 0, 35)
>`@cesta@,3,#ffd75f,\___/
>`1,0,#gray,Clique aqui e use as setas
```

`math.Clamp` impede a cesta de sair da tela.

## 4. O jogo completo

```stonescript rodar 40x14
config.title = "Pedras"
config.width = 40
config.height = 14

var cesta = 18
var px = 20
var py = 0
var pontos = 0
var recorde = storage.Get("recorde", 0)

func NovaPedra()
  px = 1 + rng % 38
  py = 0

?keyboard.Down(left)
  cesta--
?keyboard.Down(right)
  cesta++
cesta = math.Clamp(cesta, 0, 35)

// A pedra cai uma linha a cada 4 frames.
?time % 4 = 0
  py++
?py = 12
  ?px >= cesta & px < cesta + 5
    pontos++
    ?pontos > recorde
      recorde = pontos
      storage.Set("recorde", recorde)
  :
    pontos = 0
  NovaPedra()

>`1,0,#a8e08a,Pontos @pontos@   Recorde @recorde@
>`@px@,@py@,#d7afff,●
>`@cesta@,12,#ffd75f,\___/
```

O que há de novo:

- `func` cria uma [função](funcoes.md);
- `rng` é um número aleatório de 0 a 9999, e `%` é o resto da divisão;
- `:` é o "senão" da condição;
- `storage` [salva dados](dados.md) entre uma partida e outra;
- `config` define o [título e o tamanho](configuracao.md) da tela.

## 5. Mande para um amigo

```sh
mindstone build pedras.ss --name "Pedras"
```

Sai um executável com o jogo dentro. Quem recebe não precisa instalar nada.
Também dá para gerar um app de Android ou uma página web:
[Gerar um executável](distribuir.md).

> [!TIP]
> Mude algo e veja o que acontece: duas pedras, velocidade que aumenta com os
> pontos, três vidas.
